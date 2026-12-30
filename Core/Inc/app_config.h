#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdint.h>
#include <stdbool.h>

/* ===================== 工程级配置 ===================== */
#define APP_VERSION_STR          "1.1.0-exp"

/* 记录容量：实验版每条记录带 32 点散点图，保存最近 10 次 */
#define RECORD_MAX               10
#define RECORD_SAMPLES           32

/* 断电存储：使用 STM32F103C8 内部 Flash 最后 4 页（每页 1KB） */
#define STORE_REC_A_ADDR         0x0800F000u   /* 第 60 页 */
#define STORE_REC_B_ADDR         0x0800F400u   /* 第 61 页 */
#define STORE_SET_A_ADDR         0x0800F800u   /* 第 62 页 */
#define STORE_SET_B_ADDR         0x0800FC00u   /* 第 63 页 */
#define STORE_PAGE_SIZE          1024u

#define STORE_REC_MAGIC          0x4C524543u   /* "LREC" */
#define STORE_SET_MAGIC          0x4C534554u   /* "LSET" */
#define STORE_VERSION            1u

/* 按键长按 / 连发时间 */
#define KEY_LONG_MS              800u
#define KEY_REPEAT_MS            180u

/* 光照等级回差，避免阈值附近来回跳变 */
#define LIGHT_HYSTERESIS         40u

/* 默认阈值（ADC 原始值 0~4095） */
#define DEFAULT_T1               800u
#define DEFAULT_T2               2500u

/* 实物光敏模块的 AO 与光照强度反相：遮住时 ADC 变大、照亮时 ADC 变小。
 * 这里统一换算为“数值越大越亮”，使显示、阈值、校准、告警方向一致。
 * 若更换为同相模块，把 LIGHT_ADC_INVERT 改为 0 即可。 */
#define LIGHT_ADC_INVERT         1
#define LIGHT_ADC_MAX            4095u

/* 实验功能：自动校准为两段 10 秒平均，阈值在平均值基础上留余量 */
#define AUTO_CALIB_MS            10000u
#define AUTO_CALIB_MARGIN        150u

/* 采样周期 */
#define SENSOR_PERIOD_MS         50u
#define KEY_PERIOD_MS            10u
#define RECORD_PERIOD_MS         100u
#define UI_PERIOD_MS             100u

/* ===================== 基础数据类型 ===================== */

/* 光照等级：弱 / 中 / 强 */
typedef enum
{
    LIGHT_WEAK = 0,
    LIGHT_MEDIUM = 1,
    LIGHT_STRONG = 2
} light_level_t;

/* 时间（不含年份，符合题目要求；year 仅用于 RTC 闰年计算） */
typedef struct
{
    uint8_t year;       /* 0~99，实际为 2000+year */
    uint8_t month;      /* 1~12 */
    uint8_t day;        /* 1~31 */
    uint8_t hour;       /* 0~23 */
    uint8_t minute;     /* 0~59 */
    uint8_t second;     /* 0~59 */
    uint8_t weekday;    /* 1~7，1=星期一 */
} app_time_t;

/* 可掉电保存的设置 */
typedef struct
{
    uint16_t t1;        /* 弱/中 分界，ADC 原始值 */
    uint16_t t2;        /* 中/强 分界，ADC 原始值 */
    uint8_t  sched_en;  /* 定时启停使能 */
    uint8_t  alarm_en;  /* 强光告警使能 */
    uint8_t  on_h, on_m, on_s;    /* 定时开启时间 */
    uint8_t  off_h, off_m, off_s; /* 定时关闭时间 */
    uint32_t time_marker;         /* 最近一次设置的时间（秒，2000-01-01 起） */
} app_settings_t;

/* 语言：0=中文，1=English，2=日本語 */
typedef enum
{
    UI_LANG_ZH = 0,
    UI_LANG_EN = 1,
    UI_LANG_JP = 2
} ui_lang_t;

/* 一条记录：起始时间 + 三个等级累计秒数 + 最多 32 点光照散点 */
typedef struct
{
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
    uint8_t  sample_count;
    uint8_t  samples[RECORD_SAMPLES]; /* 0~255，light_filtered >> 4 */
    uint16_t t1;                      /* 本次记录的弱/中阈值快照 */
    uint16_t t2;                      /* 本次记录的中/强阈值快照 */
    uint32_t dur[3];                  /* 弱 / 中 / 强，单位秒 */
} app_record_t;

/* 传感器快照 */
typedef struct
{
    uint16_t light_raw;       /* 原始 ADC 值 */
    uint16_t light_filtered;  /* 滤波后的 ADC 值 */
    uint16_t pot_raw;         /* 电位器 ADC 值 */
    uint8_t  level;           /* light_level_t */
    uint8_t  reserved;
} app_sensor_t;

/* 记录运行状态快照 */
typedef struct
{
    bool     recording;
    bool     schedule_window; /* 当前处于定时开启窗口内 */
    bool     auto_started;    /* 本次记录是否由定时功能启动 */
    bool     time_valid;      /* RTC 时间是否已被用户设置/保持 */
    uint32_t elapsed_sec;     /* 本次记录总时长 */
    uint32_t dur[3];          /* 各等级累计秒数 */
    app_time_t start;         /* 本次记录起始时间 */

    /* 记录中的散点图数据 */
    uint8_t  sample_count;
    uint8_t  samples[RECORD_SAMPLES];
    uint16_t sample_t1;
    uint16_t sample_t2;
    uint32_t sample_interval_ms;
    uint32_t sample_accum_ms;
} app_record_state_t;

#endif /* APP_CONFIG_H */
