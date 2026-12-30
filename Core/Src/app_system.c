#include "app_system.h"
#include "app_config.h"
#include "app_data.h"
#include "app_record.h"
#include "app_ui.h"
#include "bsp_adc.h"
#include "bsp_buzzer.h"
#include "bsp_ble.h"
#include "bsp_delay.h"
#include "bsp_keys.h"
#include "bsp_oled.h"
#include "bsp_rtc.h"
#include "bsp_storage.h"
#include "main.h"
#include "usart.h"
#include "FreeRTOS.h"
#include "task.h"
#include <string.h>

static void app_log(const char *text)
{
    if (text != NULL)
    {
        (void)HAL_UART_Transmit(&huart1, (uint8_t *)text, (uint16_t)strlen(text), 200);
    }
}

static void task_key(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    (void)argument;

    for (;;)
    {
        Keys_Scan();
        Buzzer_Poll();
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(KEY_PERIOD_MS));
    }
}

static void task_sensor(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    uint16_t filtered = 0;
    uint8_t level = LIGHT_MEDIUM;
    bool first = true;
    uint32_t led_tick = 0;

    (void)argument;

    for (;;)
    {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
        Buzzer_Poll();

        uint16_t light = 0, pot = 0;
        ADC_ReadBoth(&light, &pot);

#if LIGHT_ADC_INVERT
        /* 实物模块 AO 反相：遮住时 ADC 大。这里换算成“越大越亮”。 */
        light = (uint16_t)(LIGHT_ADC_MAX - light);
#endif

        app_settings_t cfg;
        Data_GetSettings(&cfg);

        if (first)
        {
            filtered = light;
            first = false;

            if (filtered < cfg.t1) level = LIGHT_WEAK;
            else if (filtered < cfg.t2) level = LIGHT_MEDIUM;
            else level = LIGHT_STRONG;
        }
        else
        {
            /* 一阶低通滤波，兼顾响应速度与显示稳定 */
            filtered = (uint16_t)(((uint32_t)filtered * 7u + light) / 8u);
        }

        /* 带回差的三档判定，避免阈值附近反复跳变 */
        if (level == LIGHT_WEAK)
        {
            if ((int32_t)filtered >= (int32_t)cfg.t1 + (int32_t)LIGHT_HYSTERESIS)
            {
                level = ((int32_t)filtered >= (int32_t)cfg.t2 + (int32_t)LIGHT_HYSTERESIS)
                            ? LIGHT_STRONG : LIGHT_MEDIUM;
            }
        }
        else if (level == LIGHT_MEDIUM)
        {
            if ((int32_t)filtered < (int32_t)cfg.t1 - (int32_t)LIGHT_HYSTERESIS)
            {
                level = LIGHT_WEAK;
            }
            else if ((int32_t)filtered >= (int32_t)cfg.t2 + (int32_t)LIGHT_HYSTERESIS)
            {
                level = LIGHT_STRONG;
            }
        }
        else /* LIGHT_STRONG */
        {
            if ((int32_t)filtered < (int32_t)cfg.t2 - (int32_t)LIGHT_HYSTERESIS)
            {
                level = ((int32_t)filtered < (int32_t)cfg.t1 - (int32_t)LIGHT_HYSTERESIS)
                            ? LIGHT_WEAK : LIGHT_MEDIUM;
            }
        }

        app_sensor_t sensor;
        sensor.light_raw = light;
        sensor.light_filtered = filtered;
        sensor.pot_raw = pot;
        sensor.level = level;
        sensor.reserved = 0;
        Data_SetSensor(&sensor);

        /* 板载 LED 心跳：记录时快闪，待机时慢闪 */
        app_record_state_t rec;
        Data_GetRecordState(&rec);
        uint32_t now = HAL_GetTick();
        uint32_t period = rec.recording ? 250u : 1000u;
        if ((now - led_tick) >= period)
        {
            led_tick = now;
            HAL_GPIO_TogglePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin);
        }
    }
}

void App_CreateTasks(void)
{
    /* 优先级：按键 > 传感器 > UI > 记录 > 存储
     * UI 任务由 CubeMX 的 defaultTask（osPriorityLow=8）承担。 */
    (void)xTaskCreate(task_key,    "key",     96,  NULL, 10, NULL);
    (void)xTaskCreate(task_sensor, "sensor",  192, NULL, 9,  NULL);
    (void)xTaskCreate(Record_Task, "record",  256, NULL, 5,  NULL);
    (void)xTaskCreate(Ble_Task,    "ble",     256, NULL, 4,  NULL);
    (void)xTaskCreate(Storage_Task,"storage", 192, NULL, 1,  NULL);
}

void App_Init(void)
{
    BSP_DelayInit();
    Buzzer_Init();
    Keys_Init();
    ADC_Init();

    Data_Init();
    Storage_Init();

    bool time_kept = RTC_Init();
    bool time_restored = false;

    if (!time_kept)
    {
        /* 无 VBAT 时 RTC 会在掉电后停走：用 Flash 中最后一次设置的时间恢复。
         * 注意：断电期间的时间无法补回；要真正持续走时需给 VBAT 加电池。 */
        app_settings_t cfg;
        app_time_t restored;
        Data_GetSettings(&cfg);
        if (cfg.time_marker != 0u && RTC_MarkerToTime(cfg.time_marker, &restored))
        {
            RTC_Set(&restored);
            RTC_MarkTimeValid();
            time_kept = true;
            time_restored = true;
        }
    }
    Data_SetTimeValid(time_kept);

    Record_Init();
    Ble_Init();

    OLED_Init();
    UI_Init();
    UI_BootSplash();

    app_log("\r\n[LightRecorder] boot, HAL + FreeRTOS\r\n");
    if (time_restored)
    {
        app_log("[LightRecorder] RTC restored from flash snapshot\r\n");
    }
    else if (time_kept)
    {
        app_log("[LightRecorder] RTC time kept\r\n");
    }
    else
    {
        app_log("[LightRecorder] RTC default time, please set\r\n");
    }
}
