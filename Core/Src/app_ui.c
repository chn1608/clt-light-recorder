#include "app_ui.h"
#include "app_config.h"
#include "app_data.h"
#include "app_record.h"
#include "bsp_oled.h"
#include "bsp_keys.h"
#include "bsp_rtc.h"
#include "bsp_storage.h"
#include "bsp_buzzer.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>
#include <string.h>

typedef enum
{
    SCREEN_HOME = 0,
    SCREEN_MENU,
    SCREEN_THRESH,
    SCREEN_TIME,
    SCREEN_SCHED,
    SCREEN_HISTORY,
    SCREEN_RECORD,
    SCREEN_CALIB,
    SCREEN_LANG,
    SCREEN_ABOUT
} screen_t;

typedef enum
{
    MODAL_NONE = 0,
    MODAL_START,
    MODAL_STOP,
    MODAL_CLEAR1,
    MODAL_CLEAR2
} modal_t;

static screen_t s_screen = SCREEN_HOME;
static modal_t  s_modal = MODAL_NONE;

static ui_lang_t s_lang = UI_LANG_ZH;

/* 三语字符串：zh / en / jp。未使用的语言仍会被字库脚本收集，确保切换不缺字。 */
#define T(zh, en, jp)  ((s_lang == UI_LANG_EN) ? (en) : ((s_lang == UI_LANG_JP) ? (jp) : (zh)))

static uint8_t s_menu_sel = 0;
static uint8_t s_menu_top = 0;

static app_settings_t s_thresh;
static uint8_t s_thresh_sel = 0;
static uint16_t s_last_pot = 0;

static app_time_t s_time_edit;
static uint8_t s_time_field = 0;

static app_settings_t s_sched_edit;
static uint8_t s_sched_field = 0;

static uint8_t s_hist_index = 0;
static bool s_graph_view = false;
static uint8_t s_lang_sel = 0;

/* 自动校准：0=遮住等待，1=遮住 10s 平均，2=手电等待，3=手电 10s 平均 */
static uint8_t s_calib_phase = 0;
static uint16_t s_calib_low = 0;
static uint16_t s_calib_high = 0;
static uint32_t s_calib_tick = 0;
static uint32_t s_calib_sum = 0;
static uint16_t s_calib_n = 0;
static bool s_record_active_seen = false;

static char s_toast[48];
static uint32_t s_toast_until = 0;

static const char *const s_menu_items[][3] =
{
    { "阈值设置", "Threshold", "しきい値" },
    { "时间设置", "Time",      "時刻設定" },
    { "定时设置", "Schedule",  "タイマー" },
    { "记录界面", "Record",    "記録画面" },
    { "记录查看", "History",   "履歴" },
    { "记录启停", "Start/Stop","記録開始停止" },
    { "自动校准", "Auto Cal",  "自動校正" },
    { "语言",     "Language",  "言語" },
    { "告警开关", "Alarm",     "警告" },
    { "数据清除", "Clear",     "データ消去" },
    { "关于",     "About",     "情報" }
};
#define MENU_COUNT  (sizeof(s_menu_items) / sizeof(s_menu_items[0]))
#define MENU_VISIBLE 3

static const char *level_text(uint8_t level)
{
    switch (level)
    {
        case LIGHT_WEAK:   return T("弱", "Low",  "弱");
        case LIGHT_STRONG: return T("强", "High", "強");
        default:           return T("中", "Mid",  "中");
    }
}

static void ui_toast(const char *text)
{
    if (text == NULL) return;
    (void)snprintf(s_toast, sizeof(s_toast), "%s", text);
    s_toast_until = HAL_GetTick() + 1800u;
}

static bool ui_toast_active(void)
{
    return (s_toast[0] != '\0') && ((int32_t)(s_toast_until - HAL_GetTick()) > 0);
}

static void fmt_time(const app_time_t *t, char *buf, size_t len)
{
    (void)snprintf(buf, len, "%02u-%02u %02u:%02u:%02u",
                   t->month, t->day, t->hour, t->minute, t->second);
}

static void fmt_hms(uint32_t seconds, char *buf, size_t len)
{
    uint32_t h = seconds / 3600u;
    uint32_t m = (seconds / 60u) % 60u;
    uint32_t s = seconds % 60u;

    if (h > 99u) h = 99u;
    (void)snprintf(buf, len, "%02lu:%02lu:%02lu",
                   (unsigned long)h, (unsigned long)m, (unsigned long)s);
}

static uint8_t days_in_month(uint8_t year, uint8_t month)
{
    static const uint8_t dim[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    uint16_t y = (uint16_t)(2000u + year);

    if (month < 1u || month > 12u) return 31;

    if (month == 2u)
    {
        bool leap = ((y % 4u) == 0u && (y % 100u) != 0u) || ((y % 400u) == 0u);
        return leap ? 29u : 28u;
    }
    return dim[month - 1u];
}

static uint8_t wrap_u8(uint8_t v, uint8_t min, uint8_t max, int dir)
{
    if (dir > 0)
    {
        return (v >= max) ? min : (uint8_t)(v + 1u);
    }
    return (v <= min) ? max : (uint8_t)(v - 1u);
}

static void ui_title(const char *text)
{
    (void)OLED_DrawUTF8(0, 0, text);
    OLED_DrawHLine(0, 15, OLED_WIDTH, OLED_WHITE);
}

static void ui_switch_screen(screen_t s)
{
    s_screen = s;

    switch (s)
    {
        case SCREEN_THRESH:
            Data_GetSettings(&s_thresh);
            s_thresh_sel = 0;
            {
                app_sensor_t sensor;
                Data_GetSensor(&sensor);
                s_last_pot = sensor.pot_raw;
            }
            break;

        case SCREEN_TIME:
            RTC_Get(&s_time_edit);
            s_time_field = 0;
            break;

        case SCREEN_SCHED:
            Data_GetSettings(&s_sched_edit);
            s_sched_field = 0;
            break;

        case SCREEN_HISTORY:
            s_hist_index = 0;
            s_graph_view = false;
            break;

        case SCREEN_RECORD:
            s_graph_view = true;   /* 记录页默认显示散点图，OK 切换回时长 */
            break;

        case SCREEN_CALIB:
            s_calib_phase = 0;
            s_calib_low = 0;
            s_calib_high = 0;
            s_calib_sum = 0;
            s_calib_n = 0;
            break;

        case SCREEN_LANG:
            s_lang_sel = (uint8_t)s_lang;
            break;

        default:
            break;
    }
}

/* ------------------------------ 绘制 ------------------------------ */

static void draw_home(const app_sensor_t *sensor, const app_record_state_t *rec,
                      const app_settings_t *cfg, const app_time_t *now)
{
    char buf[32];
    uint16_t x;

    if (Data_GetTimeValid())
    {
        fmt_time(now, buf, sizeof(buf));
        (void)OLED_DrawUTF8(0, 0, buf);
    }
    else if (((HAL_GetTick() / 500u) & 1u) == 0u)
    {
        (void)OLED_DrawUTF8(0, 0, T("请设置时间", "Set time", "時刻設定"));
    }

    if (rec->recording)
    {
        (void)OLED_DrawUTF8(120, 0, "R");
    }

    x = OLED_DrawUTF8(0, 16, T("光照:", "Lux:", "照度:"));
    (void)snprintf(buf, sizeof(buf), "%04u", sensor->light_filtered);
    x += OLED_DrawUTF8((uint8_t)x, 16, buf);
    x += OLED_DrawUTF8((uint8_t)x, 16, " [");
    x += OLED_DrawUTF8((uint8_t)x, 16, level_text(sensor->level));
    (void)OLED_DrawUTF8((uint8_t)x, 16, "]");

    (void)OLED_DrawTextf(0, 32, T("阈 %04u/%04u", "Thr %04u/%04u", "閾値 %04u/%04u"),
                         cfg->t1, cfg->t2);

    if (rec->recording)
    {
        fmt_hms(rec->elapsed_sec, buf, sizeof(buf));
        x = OLED_DrawUTF8(0, 48, T("记录 ", "REC ", "記録中 "));
        (void)OLED_DrawUTF8((uint8_t)x, 48, buf);
    }
    else if (cfg->sched_en)
    {
        (void)snprintf(buf, sizeof(buf), "%02u:%02u-%02u:%02u",
                       cfg->on_h, cfg->on_m, cfg->off_h, cfg->off_m);
        x = OLED_DrawUTF8(0, 48, T("定时 ", "Auto ", "定時 "));
        (void)OLED_DrawUTF8((uint8_t)x, 48, buf);
    }
    else
    {
        (void)OLED_DrawUTF8(0, 48, T("就绪 菜单OK", "Ready Menu:OK", "準備 メニューOK"));
    }

    if (cfg->alarm_en)
    {
        (void)OLED_DrawUTF8(120, 32, "A");
    }
}

static void draw_menu(void)
{
    char buf[16];

    ui_title(T("菜单", "Menu", "メニュー"));
    (void)snprintf(buf, sizeof(buf), "%u/%u", (unsigned)s_menu_sel + 1u, (unsigned)MENU_COUNT);
    OLED_DrawUTF8Right(OLED_WIDTH, 0, buf);

    for (uint8_t i = 0; i < MENU_VISIBLE; i++)
    {
        uint8_t idx = (uint8_t)(s_menu_top + i);
        uint8_t y = (uint8_t)(16u + i * 16u);
        if (idx >= MENU_COUNT) break;

        (void)OLED_DrawUTF8(6, y, s_menu_items[idx][s_lang]);
        if (idx == s_menu_sel)
        {
            OLED_XorRect(0, y, OLED_WIDTH, 16);
        }
    }
}

static void draw_thresh(const app_sensor_t *sensor)
{
    char buf[16];
    uint16_t x;

    ui_title(T("阈值设置", "Threshold", "しきい値"));
    (void)snprintf(buf, sizeof(buf), "%u/2", (unsigned)s_thresh_sel + 1u);
    OLED_DrawUTF8Right(OLED_WIDTH, 0, buf);

    (void)OLED_DrawTextf(0, 16, T("弱/中 %04u", "Weak/Mid %04u", "弱/中 %04u"), s_thresh.t1);
    if (s_thresh_sel == 0) OLED_XorRect(0, 16, 112, 16);

    (void)OLED_DrawTextf(0, 32, T("中/强 %04u", "Mid/High %04u", "中/強 %04u"), s_thresh.t2);
    if (s_thresh_sel == 1) OLED_XorRect(0, 32, 112, 16);

    x = OLED_DrawUTF8(0, 48, T("光照 ", "Lux ", "照度 "));
    (void)snprintf(buf, sizeof(buf), "%04u", sensor->light_filtered);
    x += OLED_DrawUTF8((uint8_t)x, 48, buf);
    x += OLED_DrawUTF8((uint8_t)x, 48, " [");
    x += OLED_DrawUTF8((uint8_t)x, 48, level_text(sensor->level));
    (void)OLED_DrawUTF8((uint8_t)x, 48, "]");
}

static void draw_time(void)
{
    char buf[8];
    const uint8_t xs[5] = {0, 24, 48, 72, 96};

    ui_title(T("时间设置", "Time", "時刻設定"));

    (void)snprintf(buf, sizeof(buf), "%02u", s_time_edit.month);
    (void)OLED_DrawUTF8(0, 16, buf);
    (void)OLED_DrawUTF8(16, 16, "-");
    (void)snprintf(buf, sizeof(buf), "%02u", s_time_edit.day);
    (void)OLED_DrawUTF8(24, 16, buf);
    (void)OLED_DrawUTF8(40, 16, " ");
    (void)snprintf(buf, sizeof(buf), "%02u", s_time_edit.hour);
    (void)OLED_DrawUTF8(48, 16, buf);
    (void)OLED_DrawUTF8(64, 16, ":");
    (void)snprintf(buf, sizeof(buf), "%02u", s_time_edit.minute);
    (void)OLED_DrawUTF8(72, 16, buf);
    (void)OLED_DrawUTF8(88, 16, ":");
    (void)snprintf(buf, sizeof(buf), "%02u", s_time_edit.second);
    (void)OLED_DrawUTF8(96, 16, buf);

    OLED_XorRect(xs[s_time_field], 16, 16, 16);

    (void)OLED_DrawUTF8(0, 32, T("UP/DOWN 调整", "UP/DOWN Adjust", "UP/DOWN 調整"));
    (void)OLED_DrawUTF8(0, 48, (s_time_field == 4u)
                        ? T("OK保存", "OK:Save", "OK保存")
                        : T("OK下一个", "OK:Next", "OK次へ"));
    OLED_DrawUTF8Right(OLED_WIDTH, 48, T("BACK取消", "BACK:Esc", "BACK戻る"));
}

static void draw_sched(void)
{
    char buf[16];
    uint16_t prefix_w, val_w, time_x, off_x;
    uint8_t y;

    ui_title(T("定时设置", "Schedule", "タイマー"));
    if (s_sched_edit.sched_en)
    {
        (void)OLED_DrawUTF8(120, 0, "*");
    }

    prefix_w = OLED_DrawUTF8(0, 16, T("启用:", "Enable:", "有効:"));
    val_w = OLED_DrawUTF8((uint8_t)prefix_w, 16,
                          s_sched_edit.sched_en ? T("是", "Yes", "はい")
                                                : T("否", "No", "いいえ"));
    if (s_sched_field == 0) OLED_XorRect(0, 16, (uint8_t)(prefix_w + val_w + 8u), 16);

    prefix_w = OLED_DrawUTF8(0, 32, T("开 ", "On ", "開始 "));
    time_x = prefix_w;
    (void)snprintf(buf, sizeof(buf), "%02u:%02u:%02u",
                   s_sched_edit.on_h, s_sched_edit.on_m, s_sched_edit.on_s);
    (void)OLED_DrawUTF8((uint8_t)time_x, 32, buf);

    (void)OLED_DrawUTF8(0, 48, T("关 ", "Off ", "終了 "));
    off_x = OLED_TextWidthUTF8(T("关 ", "Off ", "終了 "));
    (void)snprintf(buf, sizeof(buf), "%02u:%02u:%02u",
                   s_sched_edit.off_h, s_sched_edit.off_m, s_sched_edit.off_s);
    (void)OLED_DrawUTF8((uint8_t)off_x, 48, buf);

    if (s_sched_field >= 1u && s_sched_field <= 3u)
    {
        y = 32;
        OLED_XorRect((uint8_t)(time_x + (s_sched_field - 1u) * 16u), y, 16, 16);
    }
    else if (s_sched_field >= 4u)
    {
        y = 48;
        OLED_XorRect((uint8_t)(off_x + (s_sched_field - 4u) * 16u), y, 16, 16);
    }
}

/* 1px 直线，用于把相邻采样点连成趋势线 */
static void graph_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t dy = (y1 > y0) ? (y0 - y1) : (y1 - y0);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx + dy;

    for (;;)
    {
        OLED_SetPixel((uint8_t)x0, (uint8_t)y0, OLED_WHITE);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = (int16_t)(err * 2);
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* 散点图：保存 32 点，显示时按 2px 插值并连线，避免点距过大 */
static void draw_graph(const uint8_t *samples, uint8_t count,
                       uint16_t t1, uint16_t t2, const char *title, bool live)
{
    char buf[24];
    const uint8_t gx = 2, gy = 16, gw = 124, gh = 28;
    uint8_t y1, y2;

    (void)OLED_DrawUTF8(0, 0, title);
    OLED_DrawHLine(0, 15, OLED_WIDTH, OLED_WHITE);
    OLED_DrawRect(gx, gy, gw, gh, OLED_WHITE);

    y1 = (uint8_t)(gy + gh - 1u - ((uint32_t)t1 * (gh - 1u)) / 4095u);
    y2 = (uint8_t)(gy + gh - 1u - ((uint32_t)t2 * (gh - 1u)) / 4095u);
    for (uint8_t x = (uint8_t)(gx + 1u); x < (uint8_t)(gx + gw - 1u); x += 4u)
    {
        OLED_SetPixel(x, y1, OLED_WHITE);
        OLED_SetPixel(x, y2, OLED_WHITE);
    }

    if (count == 0u)
    {
        OLED_DrawUTF8Centered(24, live ? T("采样中", "Sampling", "サンプリング")
                                      : T("无数据", "No data", "データなし"));
    }
    else if (count == 1u)
    {
        uint8_t px = (uint8_t)(gx + gw / 2u);
        uint8_t py = (uint8_t)(gy + gh - 2u - ((uint16_t)samples[0] * (gh - 3u)) / 255u);
        OLED_FillRect(px, py, 2, 2, OLED_WHITE);
    }
    else
    {
        /* 原始 32 点之间先连 1px 线 */
        for (uint8_t i = 0; i + 1u < count; i++)
        {
            int16_t x1 = (int16_t)(gx + 1u + ((uint16_t)i * (gw - 3u)) / (count - 1u));
            int16_t x2 = (int16_t)(gx + 1u + ((uint16_t)(i + 1u) * (gw - 3u)) / (count - 1u));
            int16_t y_1 = (int16_t)(gy + gh - 2u - ((uint16_t)samples[i] * (gh - 3u)) / 255u);
            int16_t y_2 = (int16_t)(gy + gh - 2u - ((uint16_t)samples[i + 1u] * (gh - 3u)) / 255u);
            graph_line(x1, y_1, x2, y_2);
        }

        /* 再按 2px 间距插值补点，视觉上更接近连续曲线 */
        const uint8_t steps = (uint8_t)((gw - 3u) / 2u);
        for (uint8_t i = 0; i <= steps; i++)
        {
            uint32_t num = (uint32_t)i * (count - 1u) * 100u / steps;
            uint8_t idx = (uint8_t)(num / 100u);
            uint8_t frac = (uint8_t)(num % 100u);
            uint16_t val;

            if (idx >= (uint8_t)(count - 1u))
            {
                val = samples[count - 1u];
            }
            else
            {
                val = (uint16_t)(((uint16_t)samples[idx] * (100u - frac) +
                                  (uint16_t)samples[idx + 1u] * frac) / 100u);
            }

            uint8_t px = (uint8_t)(gx + 1u + i * 2u);
            uint8_t py = (uint8_t)(gy + gh - 2u - (val * (gh - 3u)) / 255u);
            OLED_FillRect(px, py, 1, 1, OLED_WHITE);
        }
    }

    (void)snprintf(buf, sizeof(buf), "T1:%04u T2:%04u", t1, t2);
    (void)OLED_DrawUTF8(4, 46, buf);
}

static void draw_history(void)
{
    app_record_t recs[RECORD_MAX];
    uint8_t count = 0;
    char buf[24];

    Data_GetRecords(recs, &count);

    if (count == 0u)
    {
        ui_title(T("记录查看", "History", "履歴"));
        OLED_DrawUTF8Centered(24, T("暂无记录", "No records", "記録なし"));
        return;
    }

    if (s_hist_index >= count) s_hist_index = (uint8_t)(count - 1u);

    const app_record_t *r = &recs[count - 1u - s_hist_index];

    (void)snprintf(buf, sizeof(buf), "%02u-%02u %02u:%02u:%02u",
                   r->month, r->day, r->hour, r->minute, r->second);

    if (s_graph_view)
    {
        draw_graph(r->samples, r->sample_count, r->t1, r->t2, buf, false);
        return;
    }

    (void)OLED_DrawUTF8(0, 0, buf);

    uint16_t label_w;
    label_w = OLED_DrawUTF8(0, 16, T("弱 ", "W ", "弱 "));
    fmt_hms(r->dur[0], buf, sizeof(buf));
    (void)OLED_DrawUTF8((uint8_t)label_w, 16, buf);

    (void)snprintf(buf, sizeof(buf), "%u/%u",
                   (unsigned)s_hist_index + 1u, (unsigned)count);
    OLED_DrawUTF8Right(OLED_WIDTH, 16, buf);

    label_w = OLED_DrawUTF8(0, 32, T("中 ", "M ", "中 "));
    fmt_hms(r->dur[1], buf, sizeof(buf));
    (void)OLED_DrawUTF8((uint8_t)label_w, 32, buf);

    label_w = OLED_DrawUTF8(0, 48, T("强 ", "H ", "強 "));
    fmt_hms(r->dur[2], buf, sizeof(buf));
    (void)OLED_DrawUTF8((uint8_t)label_w, 48, buf);
}

static void draw_record(const app_sensor_t *sensor, const app_record_state_t *rec)
{
    char buf[16];
    char title[24];

    fmt_hms(rec->elapsed_sec, buf, sizeof(buf));

    if (s_graph_view)
    {
        (void)snprintf(title, sizeof(title), "%s%s",
                       T("记录中 ", "REC ", "記録中 "), buf);
        draw_graph(rec->samples, rec->sample_count,
                   rec->sample_t1, rec->sample_t2, title, true);
        return;
    }

    (void)OLED_DrawUTF8(0, 0, T("记录中 ", "REC ", "記録中 "));
    (void)OLED_DrawUTF8(56, 0, buf);

    for (uint8_t i = 0; i < 3u; i++)
    {
        uint8_t y = (uint8_t)(16u + i * 16u);
        uint16_t x;
        if (sensor->level == i)
        {
            (void)OLED_DrawUTF8(0, y, ">");
        }
        x = OLED_DrawUTF8(8, y, level_text(i));
        fmt_hms(rec->dur[i], buf, sizeof(buf));
        (void)OLED_DrawUTF8((uint8_t)(x + 8u), y, buf);
    }
}

static void draw_calib(const app_sensor_t *sensor)
{
    char buf[24];

    ui_title(T("自动校准", "Auto Cal", "自動校正"));

    if (s_calib_phase == 0u)
    {
        (void)OLED_DrawUTF8(0, 16, T("遮住传感器", "Cover sensor", "センサーを遮る"));
        (void)OLED_DrawUTF8(0, 32, T("OK平均10秒", "OK: 10s avg", "OKで10秒平均"));
        (void)OLED_DrawTextf(0, 48, "ADC %04u", sensor->light_raw);
    }
    else if (s_calib_phase == 2u)
    {
        (void)OLED_DrawUTF8(0, 16, T("手电照射", "Shine light", "ライト照射"));
        (void)OLED_DrawUTF8(0, 32, T("OK平均10秒", "OK: 10s avg", "OKで10秒平均"));
        (void)OLED_DrawTextf(0, 48, "ADC %04u", sensor->light_raw);
    }
    else
    {
        uint32_t elapsed = HAL_GetTick() - s_calib_tick;
        uint32_t remain = (elapsed >= AUTO_CALIB_MS)
                            ? 0u : ((AUTO_CALIB_MS / 1000u) - elapsed / 1000u);
        uint16_t avg = (s_calib_n > 0u) ? (uint16_t)(s_calib_sum / s_calib_n) : 0u;

        (void)snprintf(buf, sizeof(buf), T("校准中 %us", "Calib %us", "校正中 %us"),
                       (unsigned)remain);
        (void)OLED_DrawUTF8(0, 16, buf);

        (void)snprintf(buf, sizeof(buf), T("平均 %04u", "Avg %04u", "平均 %04u"),
                       (unsigned)avg);
        (void)OLED_DrawUTF8(0, 32, buf);

        (void)OLED_DrawUTF8(0, 48, (s_calib_phase == 1u)
                            ? T("弱光阶段", "Low phase", "弱光段階")
                            : T("强光阶段", "High phase", "強光段階"));
    }
}

static void draw_about(void)
{
    ui_title(T("关于", "About", "情報"));
    OLED_DrawUTF8Centered(16, T("智能光照记录仪", "Light Recorder", "照度記録計"));
    (void)OLED_DrawUTF8(12, 32, "STM32F103C8T6");
    OLED_DrawUTF8Centered(48, "HAL + FreeRTOS");
}

static void draw_lang(void)
{
    static const char *const opts[3] = { "中文", "English", "日本語" };

    ui_title(T("语言", "Language", "言語"));
    for (uint8_t i = 0; i < 3u; i++)
    {
        uint8_t y = (uint8_t)(16u + i * 16u);
        (void)OLED_DrawUTF8(6, y, opts[i]);
        if (i == s_lang_sel) OLED_XorRect(0, y, OLED_WIDTH, 16);
    }
}

static void draw_modal(void)
{
    const char *title = NULL;

    switch (s_modal)
    {
        case MODAL_START:  title = T("开始记录", "Start record?", "記録開始?"); break;
        case MODAL_STOP:   title = T("停止并保存", "Stop & save?", "停止して保存?"); break;
        case MODAL_CLEAR1: title = T("清除所有记录", "Clear all?", "全記録消去?"); break;
        case MODAL_CLEAR2: title = T("再次确认清除", "Confirm clear?", "消去を確認?"); break;
        default: return;
    }

    OLED_FillRect(2, 12, 124, 40, OLED_BLACK);
    OLED_DrawRect(2, 12, 124, 40, OLED_WHITE);
    OLED_DrawUTF8Centered(16, title);
    OLED_DrawUTF8Centered(32, T("OK确认 BACK取消", "OK Yes BACK No", "OK確認 BACK取消"));
}

static void draw_toast(void)
{
    OLED_FillRect(0, 44, OLED_WIDTH, 20, OLED_BLACK);
    OLED_DrawRect(0, 44, OLED_WIDTH, 20, OLED_WHITE);
    OLED_DrawUTF8Centered(46, s_toast);
}

static void ui_render(void)
{
    app_sensor_t sensor;
    app_record_state_t rec;
    app_settings_t cfg;
    app_time_t now;

    Data_GetSensor(&sensor);
    Data_GetRecordState(&rec);
    Data_GetSettings(&cfg);
    RTC_Get(&now);

    if (s_screen == SCREEN_RECORD)
    {
        if (rec.recording)
        {
            s_record_active_seen = true;
        }
        else if (s_record_active_seen)
        {
            /* 记录已经真正开始过，之后停止才自动回主页；
             * 避免“确认开始”到记录任务响应之间的 100ms 内误判。 */
            s_screen = SCREEN_HOME;
            s_record_active_seen = false;
        }
    }

    OLED_Clear();

    switch (s_screen)
    {
        case SCREEN_HOME:    draw_home(&sensor, &rec, &cfg, &now); break;
        case SCREEN_MENU:    draw_menu(); break;
        case SCREEN_THRESH:  draw_thresh(&sensor); break;
        case SCREEN_TIME:    draw_time(); break;
        case SCREEN_SCHED:   draw_sched(); break;
        case SCREEN_HISTORY: draw_history(); break;
        case SCREEN_RECORD:  draw_record(&sensor, &rec); break;
        case SCREEN_CALIB:   draw_calib(&sensor); break;
        case SCREEN_LANG:    draw_lang(); break;
        case SCREEN_ABOUT:   draw_about(); break;
        default: break;
    }

    if (s_modal != MODAL_NONE)
    {
        draw_modal();
    }

    if (ui_toast_active())
    {
        draw_toast();
    }

    OLED_Flush();
}

/* ------------------------------ 动作 ------------------------------ */

static void save_settings(const app_settings_t *cfg)
{
    Data_SetSettings(cfg);
    Storage_RequestSaveSettings();
}

static void request_toggle(void)
{
    app_settings_t cfg;
    app_record_state_t st;
    Data_GetSettings(&cfg);
    Data_GetRecordState(&st);

    if (cfg.sched_en)
    {
        ui_toast(T("定时模式下禁用", "Schedule mode", "タイマー中"));
        return;
    }

    s_modal = st.recording ? MODAL_STOP : MODAL_START;
}

static void modal_ok(void)
{
    switch (s_modal)
    {
        case MODAL_START:
            Record_RequestStart();
            s_modal = MODAL_NONE;
            s_graph_view = true;
            s_screen = SCREEN_RECORD;
            s_record_active_seen = false;
            ui_toast(T("已开始", "Started", "開始"));
            break;

        case MODAL_STOP:
            Record_RequestStop();
            s_modal = MODAL_NONE;
            s_screen = SCREEN_HOME;
            ui_toast(T("已停止", "Stopped", "停止"));
            break;

        case MODAL_CLEAR1:
            s_modal = MODAL_CLEAR2;
            break;

        case MODAL_CLEAR2:
            Storage_RequestClearRecords();
            s_modal = MODAL_NONE;
            ui_toast(T("记录已清除", "Cleared", "消去完了"));
            break;

        default:
            s_modal = MODAL_NONE;
            break;
    }
}

static void adjust_thresh(int dir)
{
    if (dir > 0)
    {
        if (s_thresh_sel == 0u)
        {
            s_thresh.t1 = (uint16_t)((s_thresh.t1 > 3940u) ? 3950u : (s_thresh.t1 + 10u));
        }
        else
        {
            s_thresh.t2 = (uint16_t)((s_thresh.t2 > 4080u) ? 4095u : (s_thresh.t2 + 10u));
        }
    }
    else
    {
        if (s_thresh_sel == 0u)
        {
            s_thresh.t1 = (uint16_t)((s_thresh.t1 < 60u) ? 50u : (s_thresh.t1 - 10u));
        }
        else
        {
            s_thresh.t2 = (uint16_t)((s_thresh.t2 < 160u) ? 150u : (s_thresh.t2 - 10u));
        }
    }

    if (s_thresh.t1 + 100u >= s_thresh.t2)
    {
        if (s_thresh_sel == 0u) s_thresh.t1 = (uint16_t)(s_thresh.t2 - 100u);
        else                    s_thresh.t2 = (uint16_t)(s_thresh.t1 + 100u);
    }
}

static void adjust_time(int dir)
{
    switch (s_time_field)
    {
        case 0:
            s_time_edit.month = wrap_u8(s_time_edit.month, 1, 12, dir);
            break;
        case 1:
        {
            uint8_t dim = days_in_month(s_time_edit.year, s_time_edit.month);
            s_time_edit.day = wrap_u8(s_time_edit.day, 1, dim, dir);
            break;
        }
        case 2:
            s_time_edit.hour = wrap_u8(s_time_edit.hour, 0, 23, dir);
            break;
        case 3:
            s_time_edit.minute = wrap_u8(s_time_edit.minute, 0, 59, dir);
            break;
        case 4:
            s_time_edit.second = wrap_u8(s_time_edit.second, 0, 59, dir);
            break;
        default:
            break;
    }

    uint8_t dim = days_in_month(s_time_edit.year, s_time_edit.month);
    if (s_time_edit.day > dim) s_time_edit.day = dim;
}

static void adjust_sched(int dir)
{
    switch (s_sched_field)
    {
        case 0:
            s_sched_edit.sched_en = (dir > 0) ? 1u : 0u;
            break;
        case 1: s_sched_edit.on_h  = wrap_u8(s_sched_edit.on_h, 0, 23, dir); break;
        case 2: s_sched_edit.on_m  = wrap_u8(s_sched_edit.on_m, 0, 59, dir); break;
        case 3: s_sched_edit.on_s  = wrap_u8(s_sched_edit.on_s, 0, 59, dir); break;
        case 4: s_sched_edit.off_h = wrap_u8(s_sched_edit.off_h, 0, 23, dir); break;
        case 5: s_sched_edit.off_m = wrap_u8(s_sched_edit.off_m, 0, 59, dir); break;
        case 6: s_sched_edit.off_s = wrap_u8(s_sched_edit.off_s, 0, 59, dir); break;
        default: break;
    }
}

static void menu_enter(void)
{
    switch (s_menu_sel)
    {
        case 0: ui_switch_screen(SCREEN_THRESH); break;
        case 1: ui_switch_screen(SCREEN_TIME); break;
        case 2: ui_switch_screen(SCREEN_SCHED); break;
        case 3:
        {
            app_record_state_t st;
            Data_GetRecordState(&st);
            if (st.recording)
            {
                s_record_active_seen = true;
                ui_switch_screen(SCREEN_RECORD);
            }
            else ui_toast(T("未在记录", "Not recording", "記録なし"));
            break;
        }
        case 4: ui_switch_screen(SCREEN_HISTORY); break;
        case 5: request_toggle(); break;
        case 6: ui_switch_screen(SCREEN_CALIB); break;
        case 7: ui_switch_screen(SCREEN_LANG); break;
        case 8:
        {
            app_settings_t cfg;
            Data_GetSettings(&cfg);
            cfg.alarm_en = cfg.alarm_en ? 0u : 1u;
            save_settings(&cfg);
            ui_toast(cfg.alarm_en ? T("告警已开", "Alarm ON", "警告ON")
                                   : T("告警已关", "Alarm OFF", "警告OFF"));
            break;
        }
        case 9: s_modal = MODAL_CLEAR1; break;
        case 10: ui_switch_screen(SCREEN_ABOUT); break;
        default: break;
    }
}

static void calib_finish(uint16_t high)
{
    if (high <= s_calib_low + 200u)
    {
        s_calib_phase = 0u;
        ui_toast(T("校准失败请重试", "Calib failed", "校正失敗"));
        return;
    }

    Data_GetSettings(&s_thresh);
    uint16_t t1 = (uint16_t)(s_calib_low + AUTO_CALIB_MARGIN);
    uint16_t t2 = (uint16_t)(high - AUTO_CALIB_MARGIN);

    if (t1 < 50u) t1 = 50u;
    if (t2 > 4095u) t2 = 4095u;
    if (t1 + 200u >= t2)
    {
        t1 = (uint16_t)(s_calib_low + 50u);
        t2 = (uint16_t)(high - 50u);
    }

    s_thresh.t1 = t1;
    s_thresh.t2 = t2;
    save_settings(&s_thresh);

    s_calib_phase = 0u;
    ui_toast(T("校准完成", "Calib done", "校正完了"));
    s_screen = SCREEN_MENU;
}

/* 每 100ms 调一次：累计 10 秒平均值，满 10 秒自动进入下一阶段 */
static void ui_calib_tick(void)
{
    if (s_screen != SCREEN_CALIB || (s_calib_phase != 1u && s_calib_phase != 3u))
    {
        return;
    }

    app_sensor_t sensor;
    Data_GetSensor(&sensor);
    s_calib_sum += sensor.light_filtered;
    s_calib_n++;

    if ((HAL_GetTick() - s_calib_tick) >= AUTO_CALIB_MS)
    {
        uint16_t avg = (s_calib_n > 0u) ? (uint16_t)(s_calib_sum / s_calib_n) : 0u;
        s_calib_sum = 0;
        s_calib_n = 0;

        if (s_calib_phase == 1u)
        {
            s_calib_low = avg;
            s_calib_phase = 2u;
            ui_toast(T("弱光平均完成", "Low avg done", "弱光平均完了"));
        }
        else
        {
            s_calib_high = avg;
            calib_finish(s_calib_high);
        }
    }
}

static void handle_screen_key(const key_msg_t *msg)
{
    int dir = 0;
    bool is_adjust = (msg->evt == KEY_EVT_SHORT) || (msg->evt == KEY_EVT_REPEAT);

    switch (s_screen)
    {
        case SCREEN_HOME:
            if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
            {
                s_screen = SCREEN_MENU;
            }
            break;

        case SCREEN_MENU:
            if (msg->key == KEY_UP && is_adjust)
            {
                if (s_menu_sel > 0u) s_menu_sel--;
                else s_menu_sel = (uint8_t)(MENU_COUNT - 1u);
            }
            else if (msg->key == KEY_DOWN && is_adjust)
            {
                if (s_menu_sel + 1u < MENU_COUNT) s_menu_sel++;
                else s_menu_sel = 0;
            }
            else if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
            {
                menu_enter();
            }
            else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
            {
                s_screen = SCREEN_HOME;
            }

            if (s_menu_sel < s_menu_top) s_menu_top = s_menu_sel;
            if (s_menu_sel >= s_menu_top + MENU_VISIBLE)
            {
                s_menu_top = (uint8_t)(s_menu_sel - MENU_VISIBLE + 1u);
            }
            break;

        case SCREEN_THRESH:
            if (msg->key == KEY_UP && is_adjust)
            {
                adjust_thresh(+1);
                dir = 1;
            }
            else if (msg->key == KEY_DOWN && is_adjust)
            {
                adjust_thresh(-1);
                dir = -1;
            }
            else if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
            {
                s_thresh_sel ^= 1u;
            }
            else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
            {
                save_settings(&s_thresh);
                ui_toast(T("阈值已保存", "Thr saved", "しきい値保存"));
                s_screen = SCREEN_MENU;
            }

            if (dir != 0)
            {
                app_sensor_t sensor;
                Data_GetSensor(&sensor);
                s_last_pot = sensor.pot_raw;
            }
            break;

        case SCREEN_TIME:
            if (msg->key == KEY_UP && is_adjust) adjust_time(+1);
            else if (msg->key == KEY_DOWN && is_adjust) adjust_time(-1);
            else if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
            {
                if (s_time_field < 4u) s_time_field++;
                else
                {
                    s_time_edit.weekday = RTC_CalcWeekday(s_time_edit.year,
                                                          s_time_edit.month,
                                                          s_time_edit.day);
                    RTC_Set(&s_time_edit);
                    RTC_MarkTimeValid();
                    Data_SetTimeValid(true);

                    /* 把本次设置的时间快照存入 Flash；无 VBAT 时上电可恢复 */
                    app_settings_t cfg;
                    Data_GetSettings(&cfg);
                    cfg.time_marker = RTC_TimeToMarker(&s_time_edit);
                    save_settings(&cfg);

                    ui_toast(T("时间已保存", "Time saved", "時刻保存"));
                    s_screen = SCREEN_MENU;
                }
            }
            else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
            {
                s_screen = SCREEN_MENU;
            }
            break;

        case SCREEN_SCHED:
            if (msg->key == KEY_UP && is_adjust) adjust_sched(+1);
            else if (msg->key == KEY_DOWN && is_adjust) adjust_sched(-1);
            else if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
            {
                if (s_sched_field < 6u) s_sched_field++;
                else
                {
                    save_settings(&s_sched_edit);
                    ui_toast(s_sched_edit.sched_en ? T("定时已启用", "Schedule ON", "タイマーON")
                                                   : T("定时已关闭", "Schedule OFF", "タイマーOFF"));
                    s_screen = SCREEN_MENU;
                }
            }
            else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
            {
                save_settings(&s_sched_edit);
                ui_toast(T("设置已保存", "Saved", "保存完了"));
                s_screen = SCREEN_MENU;
            }
            break;

        case SCREEN_HISTORY:
        {
            uint8_t count = 0;
            app_record_t recs[RECORD_MAX];
            Data_GetRecords(recs, &count);

            if (msg->key == KEY_UP && is_adjust && s_hist_index + 1u < count)
            {
                s_hist_index++;
            }
            else if (msg->key == KEY_DOWN && is_adjust && s_hist_index > 0u)
            {
                s_hist_index--;
            }
            else if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT && count > 0u)
            {
                s_graph_view = !s_graph_view;
            }
            else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
            {
                s_screen = SCREEN_MENU;
            }
            break;
        }

        case SCREEN_RECORD:
            if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
            {
                s_graph_view = !s_graph_view;
            }
            else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
            {
                s_screen = SCREEN_HOME;
            }
            break;

        case SCREEN_CALIB:
            if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
            {
                if (s_calib_phase == 0u)
                {
                    s_calib_phase = 1u;
                    s_calib_tick = HAL_GetTick();
                    s_calib_sum = 0;
                    s_calib_n = 0;
                }
                else if (s_calib_phase == 2u)
                {
                    s_calib_phase = 3u;
                    s_calib_tick = HAL_GetTick();
                    s_calib_sum = 0;
                    s_calib_n = 0;
                }
            }
            else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
            {
                s_calib_phase = 0u;
                s_screen = SCREEN_MENU;
            }
            break;

        case SCREEN_LANG:
            if (msg->key == KEY_UP && is_adjust)
            {
                s_lang_sel = (s_lang_sel == 0u) ? 2u : (uint8_t)(s_lang_sel - 1u);
            }
            else if (msg->key == KEY_DOWN && is_adjust)
            {
                s_lang_sel = (s_lang_sel >= 2u) ? 0u : (uint8_t)(s_lang_sel + 1u);
            }
            else if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
            {
                s_lang = (ui_lang_t)s_lang_sel;
                Data_SetLanguage((uint8_t)s_lang);
                {
                    app_settings_t cfg;
                    Data_GetSettings(&cfg);
                    save_settings(&cfg);
                }
                ui_toast(T("语言已切换", "Language set", "言語変更"));
                s_screen = SCREEN_MENU;
            }
            else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
            {
                s_screen = SCREEN_MENU;
            }
            break;

        case SCREEN_ABOUT:
            if ((msg->key == KEY_BACK || msg->key == KEY_OK) && msg->evt != KEY_EVT_REPEAT)
            {
                s_screen = SCREEN_MENU;
            }
            break;

        default:
            break;
    }
}

static void ui_handle_key(const key_msg_t *msg)
{
    if (s_modal != MODAL_NONE)
    {
        if (msg->key == KEY_OK && msg->evt != KEY_EVT_REPEAT)
        {
            modal_ok();
        }
        else if (msg->key == KEY_BACK && msg->evt != KEY_EVT_REPEAT)
        {
            s_modal = MODAL_NONE;
        }
        return;
    }

    /* REC 键：短按/长按都进入二次确认，防误触 */
    if (msg->key == KEY_REC && (msg->evt == KEY_EVT_SHORT || msg->evt == KEY_EVT_LONG))
    {
        request_toggle();
        return;
    }

    if (msg->evt == KEY_EVT_LONG)
    {
        return;
    }

    handle_screen_key(msg);
}

/* ------------------------------ 对外接口 ------------------------------ */

void UI_Init(void)
{
    uint8_t lang = Data_GetLanguage();
    s_lang = (lang > (uint8_t)UI_LANG_JP) ? UI_LANG_ZH : (ui_lang_t)lang;
    s_screen = SCREEN_HOME;
    s_modal = MODAL_NONE;
    s_menu_sel = 0;
    s_menu_top = 0;
    s_lang_sel = (uint8_t)s_lang;
    s_graph_view = false;
    s_toast[0] = '\0';
    s_toast_until = 0;
    s_record_active_seen = false;
}

void UI_BootSplash(void)
{
    OLED_Clear();
    OLED_DrawUTF8Centered(14, T("智能光照记录仪", "Light Recorder", "照度記録計"));
    OLED_DrawUTF8Centered(32, "HAL + FreeRTOS");
    OLED_DrawUTF8Centered(48, "STM32F103C8T6");
    OLED_Flush();
    HAL_Delay(1500);
}

void UI_Task(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    key_msg_t msg;

    (void)argument;

    UI_Init();

    for (;;)
    {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(UI_PERIOD_MS));
        Buzzer_Poll();

        while (Keys_GetQueue() != NULL &&
               xQueueReceive(Keys_GetQueue(), &msg, 0) == pdTRUE)
        {
            ui_handle_key(&msg);
        }

        ui_calib_tick();

        /* 阈值界面中，电位器实时调节当前选中的阈值 */
        if (s_screen == SCREEN_THRESH)
        {
            app_sensor_t sensor;
            Data_GetSensor(&sensor);

            int diff = (int)sensor.pot_raw - (int)s_last_pot;
            if (diff > 25 || diff < -25)
            {
                uint16_t v = (uint16_t)(50u + ((uint32_t)sensor.pot_raw * 4000u) / 4095u);
                if (s_thresh_sel == 0u)
                {
                    s_thresh.t1 = v;
                    if (s_thresh.t1 + 100u >= s_thresh.t2)
                        s_thresh.t1 = (uint16_t)(s_thresh.t2 - 100u);
                }
                else
                {
                    s_thresh.t2 = v;
                    if (s_thresh.t2 <= s_thresh.t1 + 100u)
                        s_thresh.t2 = (uint16_t)(s_thresh.t1 + 100u);
                }
                s_last_pot = sensor.pot_raw;
            }
        }

        ui_render();
    }
}

/* ------------------------------ 蓝牙远程接口 ------------------------------ */

void UI_GetRemoteState(ui_remote_state_t *out)
{
    if (out == NULL) return;
    out->screen = (uint8_t)s_screen;
    out->menu_sel = s_menu_sel;
    out->hist_index = s_hist_index;
    out->calib_phase = s_calib_phase;
}

void UI_RemoteMenuSelect(uint8_t idx)
{
    if (idx >= MENU_COUNT) idx = 0;
    s_modal = MODAL_NONE;
    s_menu_sel = idx;
    s_menu_top = (idx >= MENU_VISIBLE) ? (uint8_t)(idx - MENU_VISIBLE + 1u) : 0u;
    s_screen = SCREEN_MENU;
}

void UI_RemoteMenuEnter(uint8_t idx)
{
    UI_RemoteMenuSelect(idx);
    menu_enter();
}

void UI_SetLanguage(uint8_t lang)
{
    if (lang > (uint8_t)UI_LANG_JP) return;
    s_lang = (ui_lang_t)lang;
    s_lang_sel = lang;
    Data_SetLanguage(lang);

    app_settings_t cfg;
    Data_GetSettings(&cfg);
    save_settings(&cfg);
}

void UI_RemoteCalibStart(uint8_t phase)
{
    if (phase == 1u)
    {
        s_modal = MODAL_NONE;
        s_screen = SCREEN_CALIB;
        s_calib_phase = 1u;
        s_calib_tick = HAL_GetTick();
        s_calib_sum = 0;
        s_calib_n = 0;
        s_calib_low = 0;
        s_calib_high = 0;
    }
    else if (phase == 2u && s_calib_phase == 2u)
    {
        s_calib_phase = 3u;
        s_calib_tick = HAL_GetTick();
        s_calib_sum = 0;
        s_calib_n = 0;
    }
    else if (phase == 0u)
    {
        s_calib_phase = 0u;
        s_screen = SCREEN_MENU;
    }
}
