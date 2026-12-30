#ifndef BSP_RTC_H
#define BSP_RTC_H

#include <stdint.h>
#include <stdbool.h>
#include "app_config.h"

/* 初始化内部 RTC：优先 LSE 32.768kHz，失败自动回退 LSI。
 * 返回 true 表示掉电前的时间仍然有效（VBAT 保持或未复位）。 */
bool RTC_Init(void);

void RTC_Get(app_time_t *out);
void RTC_Set(const app_time_t *in);

/* 判断当前时间是否有效（BKP 魔数） */
bool RTC_TimeValid(void);
void RTC_MarkTimeValid(void);

/* 星期计算：1=星期一 ... 7=星期日 */
uint8_t RTC_CalcWeekday(uint8_t year, uint8_t month, uint8_t day);

/* 时间 <-> 2000-01-01 起的秒数，用于无 VBAT 时把设置时间存入 Flash */
uint32_t RTC_TimeToMarker(const app_time_t *t);
bool RTC_MarkerToTime(uint32_t marker, app_time_t *t);

#endif /* BSP_RTC_H */
