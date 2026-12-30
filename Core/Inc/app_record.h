#ifndef APP_RECORD_H
#define APP_RECORD_H

#include <stdbool.h>
#include "app_config.h"

void Record_Init(void);
void Record_Task(void *argument);

/* UI 请求：通过队列交给记录任务执行，避免并发修改 */
void Record_RequestStart(void);
void Record_RequestStop(void);
void Record_RequestToggle(void);

/* 判断当前时间是否落在定时开启窗口内（支持跨零点） */
bool Record_IsScheduleWindow(const app_settings_t *cfg, const app_time_t *now);

#endif /* APP_RECORD_H */
