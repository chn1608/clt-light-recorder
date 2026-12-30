#include "app_data.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <string.h>

static SemaphoreHandle_t s_lock = NULL;

static app_sensor_t       s_sensor;
static app_record_state_t s_record;
static app_settings_t     s_settings;
static app_record_t       s_records[RECORD_MAX];
static uint8_t            s_record_count = 0;
static uint8_t            s_language = (uint8_t)UI_LANG_ZH;

void Data_Init(void)
{
    if (s_lock == NULL)
    {
        s_lock = xSemaphoreCreateMutex();
    }

    memset(&s_sensor, 0, sizeof(s_sensor));
    memset(&s_record, 0, sizeof(s_record));
    memset(s_records, 0, sizeof(s_records));

    s_settings.t1 = DEFAULT_T1;
    s_settings.t2 = DEFAULT_T2;
    s_settings.sched_en = 0;
    s_settings.alarm_en = 0;
    s_settings.on_h = 8;  s_settings.on_m = 0;  s_settings.on_s = 0;
    s_settings.off_h = 18; s_settings.off_m = 0; s_settings.off_s = 0;
    s_settings.time_marker = 0;

    s_record.time_valid = false;
    s_record_count = 0;
    s_language = (uint8_t)UI_LANG_ZH;
}

void Data_Lock(void)
{
    if (s_lock != NULL)
    {
        (void)xSemaphoreTake(s_lock, portMAX_DELAY);
    }
}

void Data_Unlock(void)
{
    if (s_lock != NULL)
    {
        (void)xSemaphoreGive(s_lock);
    }
}

void Data_GetSensor(app_sensor_t *out)
{
    if (out == NULL) return;
    Data_Lock();
    *out = s_sensor;
    Data_Unlock();
}

void Data_SetSensor(const app_sensor_t *in)
{
    if (in == NULL) return;
    Data_Lock();
    s_sensor = *in;
    Data_Unlock();
}

void Data_GetRecordState(app_record_state_t *out)
{
    if (out == NULL) return;
    Data_Lock();
    *out = s_record;
    Data_Unlock();
}

void Data_SetRecordState(const app_record_state_t *in)
{
    if (in == NULL) return;
    Data_Lock();
    s_record = *in;
    Data_Unlock();
}

void Data_GetSettings(app_settings_t *out)
{
    if (out == NULL) return;
    Data_Lock();
    *out = s_settings;
    Data_Unlock();
}

void Data_SetSettings(const app_settings_t *in)
{
    if (in == NULL) return;

    Data_Lock();
    s_settings = *in;

    /* 阈值合法性保护：t1 必须明显小于 t2 */
    if (s_settings.t1 > 3900u) s_settings.t1 = 3900u;
    if (s_settings.t2 > 4095u) s_settings.t2 = 4095u;
    if (s_settings.t1 + 100u >= s_settings.t2)
    {
        if (s_settings.t2 >= 200u)
        {
            s_settings.t1 = s_settings.t2 - 100u;
        }
        else
        {
            s_settings.t2 = s_settings.t1 + 100u;
        }
    }
    Data_Unlock();
}

void Data_GetRecords(app_record_t *out, uint8_t *count)
{
    Data_Lock();
    if (out != NULL && s_record_count > 0)
    {
        memcpy(out, s_records, sizeof(app_record_t) * s_record_count);
    }
    if (count != NULL)
    {
        *count = s_record_count;
    }
    Data_Unlock();
}

uint8_t Data_GetRecordCount(void)
{
    uint8_t n;
    Data_Lock();
    n = s_record_count;
    Data_Unlock();
    return n;
}

bool Data_GetRecordAt(uint8_t index, app_record_t *out)
{
    bool ok = false;
    if (out == NULL) return false;
    Data_Lock();
    if (index < s_record_count)
    {
        *out = s_records[index];
        ok = true;
    }
    Data_Unlock();
    return ok;
}

void Data_SetRecords(const app_record_t *in, uint8_t count){
    Data_Lock();
    if (count > RECORD_MAX) count = RECORD_MAX;
    if (in != NULL && count > 0)
    {
        memcpy(s_records, in, sizeof(app_record_t) * count);
    }
    s_record_count = count;
    Data_Unlock();
}

void Data_AddRecord(const app_record_t *rec)
{
    if (rec == NULL) return;

    Data_Lock();
    if (s_record_count < RECORD_MAX)
    {
        s_records[s_record_count++] = *rec;
    }
    else
    {
        /* 队满则丢弃最旧的一条 */
        memmove(&s_records[0], &s_records[1], sizeof(app_record_t) * (RECORD_MAX - 1));
        s_records[RECORD_MAX - 1] = *rec;
    }
    Data_Unlock();
}

void Data_ClearRecords(void)
{
    Data_Lock();
    memset(s_records, 0, sizeof(s_records));
    s_record_count = 0;
    Data_Unlock();
}

bool Data_GetTimeValid(void)
{
    bool v;
    Data_Lock();
    v = s_record.time_valid;
    Data_Unlock();
    return v;
}

void Data_SetTimeValid(bool valid)
{
    Data_Lock();
    s_record.time_valid = valid;
    Data_Unlock();
}

uint8_t Data_GetLanguage(void)
{
    uint8_t v;
    Data_Lock();
    v = s_language;
    Data_Unlock();
    return (v > (uint8_t)UI_LANG_JP) ? (uint8_t)UI_LANG_ZH : v;
}

void Data_SetLanguage(uint8_t lang)
{
    Data_Lock();
    s_language = (lang > (uint8_t)UI_LANG_JP) ? (uint8_t)UI_LANG_ZH : lang;
    Data_Unlock();
}
