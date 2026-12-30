#ifndef APP_DATA_H
#define APP_DATA_H

#include "app_config.h"

/* 统一的数据中心：传感器、记录运行状态、设置、历史记录。
 * 所有跨任务访问都必须通过本模块的加锁接口，避免读到半更新数据。 */
void Data_Init(void);

void Data_Lock(void);
void Data_Unlock(void);

/* 传感器 */
void Data_GetSensor(app_sensor_t *out);
void Data_SetSensor(const app_sensor_t *in);

/* 记录运行状态 */
void Data_GetRecordState(app_record_state_t *out);
void Data_SetRecordState(const app_record_state_t *in);

/* 设置 */
void Data_GetSettings(app_settings_t *out);
void Data_SetSettings(const app_settings_t *in);

/* 历史记录：数组按时间从旧到新排列，最新一条在末尾 */
void Data_GetRecords(app_record_t *out, uint8_t *count);
uint8_t Data_GetRecordCount(void);
bool Data_GetRecordAt(uint8_t index, app_record_t *out);
void Data_SetRecords(const app_record_t *in, uint8_t count);
void Data_AddRecord(const app_record_t *rec);
void Data_ClearRecords(void);

/* RTC 时间是否有效（用户设置过，或 VBAT 保持） */
bool Data_GetTimeValid(void);
void Data_SetTimeValid(bool valid);

/* 界面语言：0=中文，1=English，2=日本語 */
uint8_t Data_GetLanguage(void);
void Data_SetLanguage(uint8_t lang);

#endif /* APP_DATA_H */
