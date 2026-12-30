#include "bsp_ble.h"
#include "app_data.h"
#include "app_record.h"
#include "app_ui.h"
#include "bsp_keys.h"
#include "bsp_rtc.h"
#include "bsp_storage.h"
#include "usart.h"
#include "stm32f1xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLE_RX_SIZE 256

static uint8_t s_rx_byte;
static volatile uint8_t s_rx_buf[BLE_RX_SIZE];
static volatile uint16_t s_rx_head = 0;
static volatile uint16_t s_rx_tail = 0;
static SemaphoreHandle_t s_tx_lock = NULL;

void Ble_SendLine(const char *s)
{
    if (s == NULL || s_tx_lock == NULL) return;

    if (xSemaphoreTake(s_tx_lock, pdMS_TO_TICKS(100)) == pdTRUE)
    {
        (void)HAL_UART_Transmit(&huart2, (uint8_t *)s, (uint16_t)strlen(s), 100);
        (void)xSemaphoreGive(s_tx_lock);
    }
}

static void ble_send_state(void)
{
    app_sensor_t sensor;
    app_record_state_t rec;
    app_settings_t cfg;
    app_time_t now;
    ui_remote_state_t ui;
    char buf[256];

    Data_GetSensor(&sensor);
    Data_GetRecordState(&rec);
    Data_GetSettings(&cfg);
    RTC_Get(&now);
    UI_GetRemoteState(&ui);

    (void)snprintf(buf, sizeof(buf),
        "STATE,%u,%u,%u,%u,%u,%u,%u,%lu,%lu,%lu,%lu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\r\n",
        (unsigned)ui.screen,
        (unsigned)ui.menu_sel,
        (unsigned)cfg.t1,
        (unsigned)cfg.t2,
        (unsigned)sensor.light_filtered,
        (unsigned)sensor.level,
        (unsigned)(rec.recording ? 1u : 0u),
        (unsigned long)rec.elapsed_sec,
        (unsigned long)rec.dur[0],
        (unsigned long)rec.dur[1],
        (unsigned long)rec.dur[2],
        (unsigned)(cfg.sched_en ? 1u : 0u),
        (unsigned)(cfg.alarm_en ? 1u : 0u),
        (unsigned)Data_GetLanguage(),
        (unsigned)(Data_GetTimeValid() ? 1u : 0u),
        (unsigned)now.month,
        (unsigned)now.day,
        (unsigned)now.hour,
        (unsigned)now.minute,
        (unsigned)now.second,
        (unsigned)ui.hist_index,
        (unsigned)Data_GetRecordCount(),
        (unsigned)sensor.pot_raw,
        (unsigned)cfg.on_h,
        (unsigned)cfg.on_m,
        (unsigned)cfg.on_s,
        (unsigned)cfg.off_h,
        (unsigned)cfg.off_m,
        (unsigned)cfg.off_s,
        (unsigned)ui.calib_phase);

    Ble_SendLine(buf);
}

static void ble_push_key(uint8_t key)
{
    key_msg_t msg;
    QueueHandle_t q = Keys_GetQueue();

    if (q == NULL) return;
    msg.key = key;
    msg.evt = KEY_EVT_SHORT;
    (void)xQueueSend(q, &msg, 0);
}

static void ble_save_cfg(app_settings_t *cfg)
{
    Data_SetSettings(cfg);
    Storage_RequestSaveSettings();
}

static void ble_send_history(void)
{
    uint8_t count = Data_GetRecordCount();
    char b[128];

    for (int i = (int)count - 1; i >= 0; i--)
    {
        app_record_t r;
        if (!Data_GetRecordAt((uint8_t)i, &r)) continue;
        (void)snprintf(b, sizeof(b),
            "HIST,%d,%u,%u,%u,%u,%u,%lu,%lu,%lu,%u,%u,%u\r\n",
            i, (unsigned)r.month, (unsigned)r.day,
            (unsigned)r.hour, (unsigned)r.minute, (unsigned)r.second,
            (unsigned long)r.dur[0], (unsigned long)r.dur[1],
            (unsigned long)r.dur[2], (unsigned)r.sample_count,
            (unsigned)r.t1, (unsigned)r.t2);
        Ble_SendLine(b);
    }
    (void)snprintf(b, sizeof(b), "HIST_END,%u\r\n", (unsigned)count);
    Ble_SendLine(b);
}

static void ble_handle_line(char *line)
{
    if (line[0] == 'K' && line[1] == ',')
    {
        switch (line[2])
        {
            case 'U': ble_push_key(KEY_UP); break;
            case 'D': ble_push_key(KEY_DOWN); break;
            case 'O': ble_push_key(KEY_OK); break;
            case 'B': ble_push_key(KEY_BACK); break;
            case 'R': ble_push_key(KEY_REC); break;
            default: break;
        }
    }
    else if (line[0] == 'M' && line[1] == ',')
    {
        UI_RemoteMenuSelect((uint8_t)atoi(&line[2]));
    }
    else if (line[0] == 'J' && line[1] == ',')
    {
        UI_RemoteMenuEnter((uint8_t)atoi(&line[2]));
    }
    else if (line[0] == 'L' && line[1] == ',')
    {
        UI_SetLanguage((uint8_t)atoi(&line[2]));
    }
    else if (line[0] == 'T' && line[1] == ',')
    {
        unsigned a, b;
        if (sscanf(&line[2], "%u,%u", &a, &b) == 2)
        {
            app_settings_t cfg;
            Data_GetSettings(&cfg);
            if (a < 50u) a = 50u;
            if (a > 4000u) a = 4000u;
            if (b < (a + 100u)) b = a + 100u;
            if (b > 4095u) b = 4095u;
            cfg.t1 = (uint16_t)a;
            cfg.t2 = (uint16_t)b;
            ble_save_cfg(&cfg);
        }
    }
    else if (line[0] == 'S' && line[1] == ',')
    {
        unsigned en, oh, om, os, fh, fm, fs;
        if (sscanf(&line[2], "%u,%u,%u,%u,%u,%u,%u", &en, &oh, &om, &os, &fh, &fm, &fs) == 7)
        {
            app_settings_t cfg;
            Data_GetSettings(&cfg);
            cfg.sched_en = en ? 1u : 0u;
            cfg.on_h = (uint8_t)(oh % 24u);
            cfg.on_m = (uint8_t)(om % 60u);
            cfg.on_s = (uint8_t)(os % 60u);
            cfg.off_h = (uint8_t)(fh % 24u);
            cfg.off_m = (uint8_t)(fm % 60u);
            cfg.off_s = (uint8_t)(fs % 60u);
            ble_save_cfg(&cfg);
        }
    }
    else if (line[0] == 'A' && line[1] == ',')
    {
        app_settings_t cfg;
        Data_GetSettings(&cfg);
        cfg.alarm_en = (atoi(&line[2]) != 0) ? 1u : 0u;
        ble_save_cfg(&cfg);
    }
    else if (line[0] == 'R' && line[1] == ',')
    {
        if (atoi(&line[2]) != 0) Record_RequestStart();
        else Record_RequestStop();
    }
    else if (line[0] == 'C' && line[1] == '\0')
    {
        Storage_RequestClearRecords();
    }
    else if (line[0] == 'H')
    {
        ble_send_history();
    }
    else if (line[0] == 'T' && line[1] == 'M' && line[2] == ',')
    {
        unsigned y, mo, d, h, mi, s;
        if (sscanf(&line[3], "%u,%u,%u,%u,%u,%u", &y, &mo, &d, &h, &mi, &s) == 6)
        {
            app_time_t t;
            t.year = (uint8_t)((y >= 2000u) ? (y - 2000u) : y);
            t.month = (uint8_t)mo;
            t.day = (uint8_t)d;
            t.hour = (uint8_t)h;
            t.minute = (uint8_t)mi;
            t.second = (uint8_t)s;
            t.weekday = RTC_CalcWeekday(t.year, t.month, t.day);
            RTC_Set(&t);
            RTC_MarkTimeValid();
            Data_SetTimeValid(true);
            app_settings_t cfg;
            Data_GetSettings(&cfg);
            cfg.time_marker = RTC_TimeToMarker(&t);
            ble_save_cfg(&cfg);
        }
    }
    else if (line[0] == 'C' && line[1] == 'A' && line[2] == 'L' && line[3] == ',')
    {
        UI_RemoteCalibStart((uint8_t)atoi(&line[4]));
    }
    else if (line[0] == 'Q')
    {
        ble_send_state();
    }
}

void Ble_Init(void)
{
    MX_USART2_UART_Init();

    if (s_tx_lock == NULL)
    {
        s_tx_lock = xSemaphoreCreateMutex();
    }

    (void)HAL_UART_Receive_IT(&huart2, &s_rx_byte, 1);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        uint16_t next = (uint16_t)((s_rx_head + 1u) % BLE_RX_SIZE);
        if (next != s_rx_tail)
        {
            s_rx_buf[s_rx_head] = s_rx_byte;
            s_rx_head = next;
        }
        (void)HAL_UART_Receive_IT(&huart2, &s_rx_byte, 1);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        (void)HAL_UART_Receive_IT(&huart2, &s_rx_byte, 1);
    }
}

void Ble_Task(void *argument)
{
    char line[128];
    uint8_t len = 0;
    uint32_t last_rx_tick = 0;
    TickType_t last_state = 0;

    (void)argument;

    for (;;)
    {
        while (s_rx_tail != s_rx_head)
        {
            char c = (char)s_rx_buf[s_rx_tail];
            s_rx_tail = (uint16_t)((s_rx_tail + 1u) % BLE_RX_SIZE);
            last_rx_tick = HAL_GetTick();

            if (c == '\n')
            {
                line[len] = '\0';
                if (len > 0u) ble_handle_line(line);
                len = 0;
            }
            else if (c != '\r' && len < (sizeof(line) - 1u))
            {
                line[len++] = c;
            }
        }

        /* 兼容不带换行的客户端：50ms 没有新字节就当作一条完整命令 */
        if (len > 0u && (HAL_GetTick() - last_rx_tick) >= 50u)
        {
            line[len] = '\0';
            ble_handle_line(line);
            len = 0;
        }

        if ((HAL_GetTick() - last_state) >= 500u)
        {
            last_state = HAL_GetTick();
            ble_send_state();
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
