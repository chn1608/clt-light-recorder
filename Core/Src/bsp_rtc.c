#include "bsp_rtc.h"
#include "main.h"
#include "stm32f1xx_hal.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <string.h>

#define RTC_BKP_MAGIC   0xA55Au

static RTC_HandleTypeDef s_hrtc;
static SemaphoreHandle_t s_lock = NULL;
static bool s_inited = false;

static void rtc_lock(void)
{
    if (s_lock != NULL) (void)xSemaphoreTake(s_lock, portMAX_DELAY);
}

static void rtc_unlock(void)
{
    if (s_lock != NULL) (void)xSemaphoreGive(s_lock);
}

static void rtc_wait_ready(void)
{
    uint32_t tick = HAL_GetTick();
    while ((RTC->CRL & RTC_CRL_RTOFF) == 0u && (HAL_GetTick() - tick) < 20u)
    {
    }
}

/* 直接操作 BDCR，避免 HAL 的 5 秒 LSE 超时拖慢开机 */
static bool rtc_clock_config(void)
{
    bool use_lse = false;

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_RCC_BKP_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    /* 先尝试 LSE */
    RCC->BDCR |= RCC_BDCR_LSEON;
    uint32_t tick = HAL_GetTick();
    while ((RCC->BDCR & RCC_BDCR_LSERDY) == 0u && (HAL_GetTick() - tick) < 300u)
    {
    }

    if (RCC->BDCR & RCC_BDCR_LSERDY)
    {
        use_lse = true;
        RCC->BDCR &= ~RCC_BDCR_RTCSEL;
        RCC->BDCR |= RCC_BDCR_RTCSEL_0;          /* LSE */
    }
    else
    {
        /* LSE 晶振缺失时回退到 LSI，保证功能可用 */
        RCC->CSR |= RCC_CSR_LSION;
        tick = HAL_GetTick();
        while ((RCC->CSR & RCC_CSR_LSIRDY) == 0u && (HAL_GetTick() - tick) < 100u)
        {
        }
        RCC->BDCR &= ~RCC_BDCR_RTCSEL;
        RCC->BDCR |= RCC_BDCR_RTCSEL_1;          /* LSI */
    }

    RCC->BDCR |= RCC_BDCR_RTCEN;
    return use_lse;
}

static void rtc_set_default(void)
{
    app_time_t t = { .year = 25, .month = 1, .day = 1,
                     .hour = 8, .minute = 0, .second = 0, .weekday = 3 };
    RTC_Set(&t);
    BKP->DR1 = 0;    /* 默认时间不算“有效”，提示用户设置 */
}

bool RTC_Init(void)
{
    bool time_kept = false;
    bool was_running;

    if (s_lock == NULL)
    {
        s_lock = xSemaphoreCreateMutex();
    }

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_RCC_BKP_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    was_running = ((RCC->BDCR & RCC_BDCR_RTCEN) != 0u) &&
                  ((RCC->BDCR & RCC_BDCR_RTCSEL) != 0u);

    s_hrtc.Instance = RTC;
    s_hrtc.State = HAL_RTC_STATE_READY;

    if (was_running)
    {
        /* RTC 已经在走，不重配时钟，避免每次上电清空时间 */
        time_kept = (BKP->DR1 == RTC_BKP_MAGIC);
    }
    else
    {
        bool use_lse = rtc_clock_config();
        (void)use_lse;

        s_hrtc.Init.AsynchPrediv = (use_lse ? 32767u : 39999u);
        s_hrtc.Init.OutPut = RTC_OUTPUTSOURCE_NONE;
        if (HAL_RTC_Init(&s_hrtc) != HAL_OK)
        {
            Error_Handler();
        }
    }

    s_inited = true;

    if (!time_kept)
    {
        rtc_set_default();
    }

    return time_kept;
}

void RTC_Get(app_time_t *out)
{
    RTC_TimeTypeDef t = {0};
    RTC_DateTypeDef d = {0};

    if (out == NULL) return;

    if (!s_inited)
    {
        out->year = 25; out->month = 1; out->day = 1;
        out->hour = 8; out->minute = 0; out->second = 0; out->weekday = 3;
        return;
    }

    rtc_lock();
    /* F1 要求先读时间再读日期，才能解锁影子寄存器 */
    (void)HAL_RTC_GetTime(&s_hrtc, &t, RTC_FORMAT_BIN);
    (void)HAL_RTC_GetDate(&s_hrtc, &d, RTC_FORMAT_BIN);
    rtc_unlock();

    out->year = d.Year;
    out->month = d.Month;
    out->day = d.Date;
    out->hour = t.Hours;
    out->minute = t.Minutes;
    out->second = t.Seconds;
    out->weekday = d.WeekDay;
}

void RTC_Set(const app_time_t *in)
{
    RTC_TimeTypeDef t = {0};
    RTC_DateTypeDef d = {0};

    if (in == NULL || !s_inited) return;

    t.Hours = in->hour;
    t.Minutes = in->minute;
    t.Seconds = in->second;

    d.Year = in->year;
    d.Month = in->month;
    d.Date = in->day;
    d.WeekDay = (in->weekday >= 1u && in->weekday <= 7u)
                    ? in->weekday
                    : RTC_CalcWeekday(in->year, in->month, in->day);

    rtc_lock();
    rtc_wait_ready();
    (void)HAL_RTC_SetTime(&s_hrtc, &t, RTC_FORMAT_BIN);
    rtc_wait_ready();
    (void)HAL_RTC_SetDate(&s_hrtc, &d, RTC_FORMAT_BIN);
    rtc_unlock();
}

bool RTC_TimeValid(void)
{
    return (BKP->DR1 == RTC_BKP_MAGIC);
}

void RTC_MarkTimeValid(void)
{
    HAL_PWR_EnableBkUpAccess();
    BKP->DR1 = RTC_BKP_MAGIC;
}

uint8_t RTC_CalcWeekday(uint8_t year, uint8_t month, uint8_t day)
{
    static const uint8_t t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    uint16_t y = (uint16_t)(2000u + year);

    if (month < 1u) month = 1u;
    if (month > 12u) month = 12u;
    if (month < 3u) y -= 1u;

    uint8_t w = (uint8_t)((y + y / 4u - y / 100u + y / 400u + t[month - 1u] + day) % 7u);
    return (w == 0u) ? 7u : w;
}

/* ---------------- 无 VBAT 时的时间快照辅助 ---------------- */

static bool rtc_is_leap(uint16_t year)
{
    return ((year % 4u) == 0u && (year % 100u) != 0u) || ((year % 400u) == 0u);
}

static uint8_t rtc_days_in_month(uint16_t year, uint8_t month)
{
    static const uint8_t dim[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2u) return rtc_is_leap(year) ? 29u : 28u;
    if (month < 1u || month > 12u) return 31u;
    return dim[month - 1u];
}

uint32_t RTC_TimeToMarker(const app_time_t *t)
{
    uint32_t days = 0;

    if (t == NULL) return 0;
    if (t->year > 99u || t->month < 1u || t->month > 12u) return 0;
    if (t->day < 1u || t->day > rtc_days_in_month((uint16_t)(2000u + t->year), t->month)) return 0;
    if (t->hour > 23u || t->minute > 59u || t->second > 59u) return 0;

    for (uint16_t y = 2000u; y < (uint16_t)(2000u + t->year); y++)
    {
        days += rtc_is_leap(y) ? 366u : 365u;
    }
    for (uint8_t m = 1u; m < t->month; m++)
    {
        days += rtc_days_in_month((uint16_t)(2000u + t->year), m);
    }
    days += (uint32_t)(t->day - 1u);

    return days * 86400u + (uint32_t)t->hour * 3600u +
           (uint32_t)t->minute * 60u + (uint32_t)t->second;
}

bool RTC_MarkerToTime(uint32_t marker, app_time_t *t)
{
    uint32_t days;
    uint32_t rem;
    uint16_t year = 2000u;
    uint8_t month = 1u;

    if (t == NULL || marker == 0u) return false;

    days = marker / 86400u;
    rem = marker % 86400u;

    while (days >= (rtc_is_leap(year) ? 366u : 365u))
    {
        days -= rtc_is_leap(year) ? 366u : 365u;
        year++;
        if (year > 2099u) return false;
    }
    while (days >= rtc_days_in_month(year, month))
    {
        days -= rtc_days_in_month(year, month);
        month++;
        if (month > 12u) return false;
    }

    t->year = (uint8_t)(year - 2000u);
    t->month = month;
    t->day = (uint8_t)(days + 1u);
    t->hour = (uint8_t)(rem / 3600u);
    t->minute = (uint8_t)((rem % 3600u) / 60u);
    t->second = (uint8_t)(rem % 60u);
    t->weekday = RTC_CalcWeekday(t->year, t->month, t->day);
    return true;
}
