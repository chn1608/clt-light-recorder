#include "app_record.h"
#include "app_data.h"
#include "bsp_rtc.h"
#include "bsp_storage.h"
#include "bsp_buzzer.h"
#include "bsp_ble.h"
#include "usart.h"
#include "stm32f1xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>
#include <string.h>

typedef enum
{
    REC_CMD_START = 1,
    REC_CMD_STOP,
    REC_CMD_TOGGLE
} rec_cmd_t;

static QueueHandle_t s_queue = NULL;

/* ---------------- PC 串口绘图协议 ----------------
 * 115200 8N1，单向 MCU -> PC，行协议：
 *   BEGIN,<T1>,<T2>\r\n
 *   P,<秒>,<ADC值>,<T1>,<T2>\r\n
 *   END,<点数>,<总秒数>\r\n
 * PC 工具只识别这三类行，开机日志会被忽略。
 */
static void pc_line(const char *s)
{
    if (s != NULL)
    {
        (void)HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 100);
        Ble_SendLine(s);   /* 同一套 P/BEGIN/END 也发给手机 */
    }
}

static void pc_begin(uint16_t t1, uint16_t t2)
{
    char buf[48];
    (void)snprintf(buf, sizeof(buf), "BEGIN,%u,%u\r\n", (unsigned)t1, (unsigned)t2);
    pc_line(buf);
}

static void pc_point(uint32_t sec, uint16_t light, uint16_t t1, uint16_t t2)
{
    char buf[64];
    (void)snprintf(buf, sizeof(buf), "P,%lu,%u,%u,%u\r\n",
                   (unsigned long)sec, (unsigned)light, (unsigned)t1, (unsigned)t2);
    pc_line(buf);
}

static void pc_end(uint8_t count, uint32_t duration)
{
    char buf[48];
    (void)snprintf(buf, sizeof(buf), "END,%u,%lu\r\n",
                   (unsigned)count, (unsigned long)duration);
    pc_line(buf);
}

void Record_Init(void)
{
    if (s_queue == NULL)
    {
        s_queue = xQueueCreate(8, sizeof(rec_cmd_t));
    }
}

static void record_post(rec_cmd_t cmd)
{
    if (s_queue != NULL) (void)xQueueSend(s_queue, &cmd, 0);
}

void Record_RequestStart(void)  { record_post(REC_CMD_START); }
void Record_RequestStop(void)   { record_post(REC_CMD_STOP); }
void Record_RequestToggle(void) { record_post(REC_CMD_TOGGLE); }

bool Record_IsScheduleWindow(const app_settings_t *cfg, const app_time_t *now)
{
    uint32_t on, off, cur;

    if (cfg == NULL || now == NULL || !cfg->sched_en)
    {
        return false;
    }

    on  = (uint32_t)cfg->on_h * 3600u + (uint32_t)cfg->on_m * 60u + cfg->on_s;
    off = (uint32_t)cfg->off_h * 3600u + (uint32_t)cfg->off_m * 60u + cfg->off_s;
    cur = (uint32_t)now->hour * 3600u + (uint32_t)now->minute * 60u + now->second;

    if (on == off)
    {
        return false;   /* 开=关视为不启用，避免歧义 */
    }
    if (on < off)
    {
        return (cur >= on) && (cur < off);
    }
    /* 跨零点，例如 20:00 开、06:00 关 */
    return (cur >= on) || (cur < off);
}

static void record_start(app_record_state_t *st, bool auto_start)
{
    app_time_t now;
    app_settings_t cfg;

    if (st->recording) return;

    RTC_Get(&now);
    Data_GetSettings(&cfg);

    memset(st, 0, sizeof(*st));
    st->recording = true;
    st->auto_started = auto_start;
    st->start = now;
    st->time_valid = Data_GetTimeValid();
    st->sample_t1 = cfg.t1;
    st->sample_t2 = cfg.t2;
    st->sample_interval_ms = 2000u;   /* 初始 2 秒一点，满 32 点后自动降采样 */

    Data_SetRecordState(st);
    pc_begin(st->sample_t1, st->sample_t2);
    Buzzer_Beep(60);
}

static void record_stop(app_record_state_t *st)
{
    uint32_t total;

    if (!st->recording) return;

    total = st->dur[0] + st->dur[1] + st->dur[2];

    /* 不足 1 秒的记录不保存，避免误触产生垃圾数据 */
    if (total >= 1u)
    {
        app_record_t rec;
        memset(&rec, 0, sizeof(rec));
        rec.month  = st->start.month;
        rec.day    = st->start.day;
        rec.hour   = st->start.hour;
        rec.minute = st->start.minute;
        rec.second = st->start.second;
        rec.dur[0] = st->dur[0];
        rec.dur[1] = st->dur[1];
        rec.dur[2] = st->dur[2];
        rec.sample_count = st->sample_count;
        rec.t1 = st->sample_t1;
        rec.t2 = st->sample_t2;
        memcpy(rec.samples, st->samples, sizeof(rec.samples));

        Data_AddRecord(&rec);
        Storage_RequestSaveRecords();
    }

    pc_end(st->sample_count, total);

    st->recording = false;
    st->auto_started = false;
    st->elapsed_sec = 0;
    Data_SetRecordState(st);
    Buzzer_Beep(120);
}

void Record_Task(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t last_tick = HAL_GetTick();
    uint32_t accum_ms = 0;
    rec_cmd_t cmd;

    (void)argument;

    for (;;)
    {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(RECORD_PERIOD_MS));
        Buzzer_Poll();

        uint32_t now_tick = HAL_GetTick();
        uint32_t delta_ms = now_tick - last_tick;
        last_tick = now_tick;
        if (delta_ms > 1000u) delta_ms = 1000u;

        /* 处理 UI 请求 */
        while (xQueueReceive(s_queue, &cmd, 0) == pdTRUE)
        {
            app_record_state_t st;
            app_settings_t cfg;
            Data_GetRecordState(&st);
            Data_GetSettings(&cfg);

            switch (cmd)
            {
                case REC_CMD_START:
                    if (!cfg.sched_en) record_start(&st, false);
                    break;
                case REC_CMD_STOP:
                    record_stop(&st);
                    break;
                case REC_CMD_TOGGLE:
                    if (st.recording) record_stop(&st);
                    else if (!cfg.sched_en) record_start(&st, false);
                    break;
                default:
                    break;
            }
        }

        app_record_state_t st;
        app_settings_t cfg;
        app_sensor_t sensor;
        app_time_t now;

        Data_GetRecordState(&st);
        Data_GetSettings(&cfg);
        Data_GetSensor(&sensor);
        RTC_Get(&now);

        bool time_ok = Data_GetTimeValid();
        bool in_window = time_ok && Record_IsScheduleWindow(&cfg, &now);
        bool state_changed = false;

        if (cfg.sched_en != 0u)
        {
            if (in_window)
            {
                if (!st.recording)
                {
                    record_start(&st, true);
                    state_changed = true;
                    accum_ms = 0;
                }
                else if (!st.auto_started)
                {
                    /* 定时启用前遗留的手动记录：先保存，再切换到自动记录 */
                    record_stop(&st);
                    record_start(&st, true);
                    state_changed = true;
                    accum_ms = 0;
                }
            }
            else
            {
                if (st.recording)
                {
                    record_stop(&st);
                    state_changed = true;
                }
            }
        }
        else if (st.auto_started)
        {
            /* 用户关闭定时功能时，结束自动记录 */
            record_stop(&st);
            state_changed = true;
        }

        if (st.schedule_window != in_window)
        {
            st.schedule_window = in_window;
            state_changed = true;
        }

        /* 精确到秒的累计：按实际经过的毫秒数进位 */
        if (st.recording)
        {
            accum_ms += delta_ms;
            while (accum_ms >= 1000u)
            {
                uint8_t lv = sensor.level;
                if (lv > LIGHT_STRONG) lv = LIGHT_STRONG;
                st.dur[lv]++;
                st.elapsed_sec++;
                accum_ms -= 1000u;
            }
            state_changed = true;
        }
        else
        {
            accum_ms = 0;
        }

        /* 散点采样：先 2 秒一点；满 32 点后两两平均并加倍间隔，
         * 这样整段记录都能压缩进 32 个点，而不是只显示开头。 */
        if (st.recording)
        {
            if (st.sample_interval_ms == 0u) st.sample_interval_ms = 2000u;
            st.sample_accum_ms += delta_ms;

            while (st.sample_accum_ms >= st.sample_interval_ms)
            {
                if (st.sample_count >= RECORD_SAMPLES)
                {
                    for (uint8_t i = 0; i < (RECORD_SAMPLES / 2u); i++)
                    {
                        st.samples[i] = (uint8_t)(((uint16_t)st.samples[i * 2u] +
                                                   st.samples[i * 2u + 1u]) / 2u);
                    }
                    st.sample_count = RECORD_SAMPLES / 2u;
                    st.sample_interval_ms *= 2u;
                }

                uint8_t v = (uint8_t)(sensor.light_filtered >> 4);
                st.samples[st.sample_count++] = v;
                pc_point(st.elapsed_sec, sensor.light_filtered, st.sample_t1, st.sample_t2);
                st.sample_accum_ms -= st.sample_interval_ms;
                state_changed = true;
            }
        }
        else
        {
            st.sample_accum_ms = 0;
        }

        if (state_changed)
        {
            Data_SetRecordState(&st);
        }

        /* 强光告警：记录与否都生效，每 2 秒响 80ms */
        if (cfg.alarm_en && sensor.level == LIGHT_STRONG)
        {
            static uint32_t last_alarm = 0;
            if ((HAL_GetTick() - last_alarm) >= 2000u)
            {
                last_alarm = HAL_GetTick();
                Buzzer_Beep(80);
            }
        }
    }
}
