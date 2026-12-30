#ifndef BSP_STORAGE_H
#define BSP_STORAGE_H

#include <stdint.h>
#include <stdbool.h>
#include "app_config.h"

/* 上电时从内部 Flash 恢复设置与历史记录 */
void Storage_Init(void);

/* 由其他任务投递保存请求，真正的擦写发生在低优先级存储任务中 */
void Storage_RequestSaveSettings(void);
void Storage_RequestSaveRecords(void);
void Storage_RequestClearRecords(void);

/* 存储任务主体 */
void Storage_Task(void *argument);

#endif /* BSP_STORAGE_H */
