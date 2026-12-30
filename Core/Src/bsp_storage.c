#include "bsp_storage.h"
#include "app_data.h"
#include "stm32f1xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <string.h>

/* 存储头：20 字节，按 4 字节对齐 */
typedef struct
{
    uint32_t magic;
    uint16_t version;
    uint16_t count;
    uint32_t seq;
    uint32_t crc;
    uint32_t reserved;
} store_header_t;

/* 基础版记录格式（无散点），仅用于升级时迁移旧记录 */
typedef struct
{
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
    uint8_t  reserved[3];
    uint32_t dur[3];
} legacy_record_t;

typedef enum
{
    STORE_MSG_SAVE_SETTINGS = 1,
    STORE_MSG_SAVE_RECORDS,
    STORE_MSG_CLEAR_RECORDS
} store_msg_t;

static QueueHandle_t s_queue = NULL;

static uint32_t s_rec_addr = STORE_REC_A_ADDR;
static uint32_t s_rec_seq  = 0;
static uint32_t s_set_addr = STORE_SET_A_ADDR;
static uint32_t s_set_seq  = 0;

/* 仅存储任务使用，避免占用任务栈 */
static uint8_t  s_write_buf[STORE_PAGE_SIZE];
static app_record_t s_rec_tmp[RECORD_MAX];
static app_settings_t s_set_tmp;

/* CRC16-CCITT，足够检测 Flash 写入/擦除异常 */
static uint16_t crc16_update(uint16_t crc, const void *data, uint32_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    while (len--)
    {
        crc ^= (uint16_t)(*p++) << 8;
        for (uint8_t i = 0; i < 8u; i++)
        {
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u)
                                  : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

static uint16_t store_crc(const store_header_t *hdr, const void *payload, uint32_t len)
{
    uint16_t crc = 0xFFFFu;
    crc = crc16_update(crc, hdr, 12u);   /* magic~seq，不含 crc 本身 */
    crc = crc16_update(crc, payload, len);
    return crc;
}

static bool seq_newer(uint32_t a, uint32_t b)
{
    return (int32_t)(a - b) > 0;
}

/* 从 Flash 读取并校验一个 bank；成功返回 payload 长度，失败返回 0 */
static uint32_t store_read_bank(uint32_t addr, uint32_t magic,
                                void *payload, uint32_t payload_max,
                                uint16_t *count, uint32_t *seq, uint32_t *meta)
{
    const store_header_t *hdr = (const store_header_t *)(uintptr_t)addr;
    uint32_t len;

    if (hdr->magic != magic || hdr->version != STORE_VERSION)
    {
        return 0;
    }

    len = (uint32_t)hdr->count * ((magic == STORE_REC_MAGIC)
                                      ? sizeof(app_record_t)
                                      : sizeof(app_settings_t));

    if (magic == STORE_SET_MAGIC)
    {
        len = sizeof(app_settings_t);
    }

    if (len > payload_max || (sizeof(store_header_t) + len) > STORE_PAGE_SIZE)
    {
        return 0;
    }

    if (store_crc(hdr, (const void *)(addr + sizeof(store_header_t)), len) != hdr->crc)
    {
        return 0;
    }

    if (len > 0u)
    {
        memcpy(payload, (const void *)(addr + sizeof(store_header_t)), len);
    }
    if (count != NULL) *count = hdr->count;
    if (seq != NULL)   *seq = hdr->seq;
    if (meta != NULL)  *meta = hdr->reserved;

    /* 空记录 bank（count=0）也是合法状态，返回 1 表示校验通过 */
    return (len == 0u) ? 1u : len;
}

/* 读取基础版 20 字节记录 bank，用于升级迁移；成功返回 payload 长度 */
static uint32_t store_read_legacy(uint32_t addr, uint32_t magic,
                                  void *payload, uint32_t payload_max,
                                  uint16_t *count, uint32_t *seq)
{
    const store_header_t *hdr = (const store_header_t *)(uintptr_t)addr;
    uint32_t len;

    if (hdr->magic != magic || hdr->version != STORE_VERSION) return 0;

    len = (uint32_t)hdr->count * sizeof(legacy_record_t);
    if (len > payload_max || (sizeof(store_header_t) + len) > STORE_PAGE_SIZE) return 0;
    if (store_crc(hdr, (const void *)(addr + sizeof(store_header_t)), len) != hdr->crc) return 0;

    if (len > 0u) memcpy(payload, (const void *)(addr + sizeof(store_header_t)), len);
    if (count != NULL) *count = hdr->count;
    if (seq != NULL)   *seq = hdr->seq;
    return (len == 0u) ? 1u : len;
}

/* 擦除并写入一个 bank，掉电时另一个 bank 仍然完整 */
static bool store_write_bank(uint32_t addr, uint32_t magic, uint32_t seq,
                             uint16_t count, const void *payload, uint32_t len,
                             uint32_t meta)
{
    store_header_t hdr;
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t page_error = 0;
    uint32_t total;
    bool ok = false;

    if ((sizeof(store_header_t) + len) > sizeof(s_write_buf))
    {
        return false;
    }

    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = magic;
    hdr.version = STORE_VERSION;
    hdr.count = count;
    hdr.seq = seq;
    hdr.reserved = meta;      /* 设置 bank：语言；记录 bank：0 */
    hdr.crc = store_crc(&hdr, payload, len);

    memset(s_write_buf, 0xFF, sizeof(s_write_buf));
    memcpy(s_write_buf, &hdr, sizeof(hdr));
    memcpy(s_write_buf + sizeof(hdr), payload, len);
    total = sizeof(hdr) + len;
    if (total & 1u) total++;   /* 半字编程，长度取偶 */

    HAL_FLASH_Unlock();

    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = addr;
    erase.NbPages = 1;

    if (HAL_FLASHEx_Erase(&erase, &page_error) != HAL_OK)
    {
        HAL_FLASH_Lock();
        return false;
    }

    for (uint32_t i = 0; i < total; i += 2u)
    {
        uint16_t half;
        memcpy(&half, &s_write_buf[i], sizeof(half));
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, addr + i, half) != HAL_OK)
        {
            HAL_FLASH_Lock();
            return false;
        }
    }

    HAL_FLASH_Lock();

    /* 回读校验 */
    ok = (memcmp((const void *)(uintptr_t)addr, s_write_buf, total) == 0);
    return ok;
}

static void storage_save_settings(void)
{
    uint32_t next_seq;
    uint32_t target;

    Data_GetSettings(&s_set_tmp);
    target = (s_set_addr == STORE_SET_A_ADDR) ? STORE_SET_B_ADDR : STORE_SET_A_ADDR;
    next_seq = s_set_seq + 1u;

    if (store_write_bank(target, STORE_SET_MAGIC, next_seq, 1u,
                         &s_set_tmp, sizeof(s_set_tmp), (uint32_t)Data_GetLanguage()))
    {
        s_set_addr = target;
        s_set_seq = next_seq;
    }
}

static void storage_save_records(void)
{
    uint8_t count = 0;
    uint32_t next_seq;
    uint32_t target;

    Data_GetRecords(s_rec_tmp, &count);
    target = (s_rec_addr == STORE_REC_A_ADDR) ? STORE_REC_B_ADDR : STORE_REC_A_ADDR;
    next_seq = s_rec_seq + 1u;

    if (store_write_bank(target, STORE_REC_MAGIC, next_seq, count,
                         s_rec_tmp, (uint32_t)count * sizeof(app_record_t), 0u))
    {
        s_rec_addr = target;
        s_rec_seq = next_seq;
    }
}

void Storage_Init(void)
{
    uint16_t count_a = 0, count_b = 0;
    uint32_t seq_a = 0, seq_b = 0;
    uint32_t meta_a = 0, meta_b = 0;
    uint32_t len_a, len_b;
    bool rec_loaded = false;
    static app_record_t rec_buf_a[RECORD_MAX];
    static app_record_t rec_buf_b[RECORD_MAX];
    static app_settings_t set_a;
    static app_settings_t set_b;

    if (s_queue == NULL)
    {
        s_queue = xQueueCreate(8, sizeof(store_msg_t));
    }

    len_a = store_read_bank(STORE_REC_A_ADDR, STORE_REC_MAGIC, rec_buf_a,
                            sizeof(rec_buf_a), &count_a, &seq_a, NULL);
    len_b = store_read_bank(STORE_REC_B_ADDR, STORE_REC_MAGIC, rec_buf_b,
                            sizeof(rec_buf_b), &count_b, &seq_b, NULL);

    if (len_a > 0u && (len_b == 0u || seq_newer(seq_a, seq_b)))
    {
        Data_SetRecords(rec_buf_a, (uint8_t)count_a);
        s_rec_addr = STORE_REC_A_ADDR;
        s_rec_seq = seq_a;
        rec_loaded = true;
    }
    else if (len_b > 0u)
    {
        Data_SetRecords(rec_buf_b, (uint8_t)count_b);
        s_rec_addr = STORE_REC_B_ADDR;
        s_rec_seq = seq_b;
        rec_loaded = true;
    }

    /* 基础版记录是 20 字节无图格式，升级时迁移为“无散点”的新记录 */
    if (!rec_loaded)
    {
        uint16_t lc_a = 0, lc_b = 0;
        uint32_t ls_a = 0, ls_b = 0;
        uint32_t la = store_read_legacy(STORE_REC_A_ADDR, STORE_REC_MAGIC,
                                        s_write_buf, sizeof(s_write_buf), &lc_a, &ls_a);
        uint32_t lb = store_read_legacy(STORE_REC_B_ADDR, STORE_REC_MAGIC,
                                        rec_buf_b, sizeof(rec_buf_b), &lc_b, &ls_b);
        uint8_t* src = NULL;
        uint16_t cnt = 0;
        uint32_t addr = 0;
        uint32_t seq = 0;

        if (la > 0u && (lb == 0u || seq_newer(ls_a, ls_b)))
        {
            src = s_write_buf; cnt = lc_a; addr = STORE_REC_A_ADDR; seq = ls_a;
        }
        else if (lb > 0u)
        {
            src = (uint8_t *)rec_buf_b; cnt = lc_b; addr = STORE_REC_B_ADDR; seq = ls_b;
        }

        if (src != NULL)
        {
            uint8_t n = (cnt > RECORD_MAX) ? (uint8_t)RECORD_MAX : (uint8_t)cnt;
            uint16_t start = (uint16_t)(cnt - n);
            const legacy_record_t *old = (const legacy_record_t *)src;
            for (uint8_t i = 0; i < n; i++)
            {
                app_record_t nr;
                memset(&nr, 0, sizeof(nr));
                nr.month  = old[start + i].month;
                nr.day    = old[start + i].day;
                nr.hour   = old[start + i].hour;
                nr.minute = old[start + i].minute;
                nr.second = old[start + i].second;
                nr.dur[0] = old[start + i].dur[0];
                nr.dur[1] = old[start + i].dur[1];
                nr.dur[2] = old[start + i].dur[2];
                rec_buf_a[i] = nr;
            }
            Data_SetRecords(rec_buf_a, n);
            s_rec_addr = addr;
            s_rec_seq = seq;
        }
    }

    len_a = store_read_bank(STORE_SET_A_ADDR, STORE_SET_MAGIC, &set_a,
                            sizeof(set_a), NULL, &seq_a, &meta_a);
    len_b = store_read_bank(STORE_SET_B_ADDR, STORE_SET_MAGIC, &set_b,
                            sizeof(set_b), NULL, &seq_b, &meta_b);

    if (len_a > 0u && (len_b == 0u || seq_newer(seq_a, seq_b)))
    {
        Data_SetSettings(&set_a);
        Data_SetLanguage((uint8_t)meta_a);
        s_set_addr = STORE_SET_A_ADDR;
        s_set_seq = seq_a;
    }
    else if (len_b > 0u)
    {
        Data_SetSettings(&set_b);
        Data_SetLanguage((uint8_t)meta_b);
        s_set_addr = STORE_SET_B_ADDR;
        s_set_seq = seq_b;
    }
}

void Storage_RequestSaveSettings(void)
{
    store_msg_t msg = STORE_MSG_SAVE_SETTINGS;
    if (s_queue != NULL) (void)xQueueSend(s_queue, &msg, 0);
}

void Storage_RequestSaveRecords(void)
{
    store_msg_t msg = STORE_MSG_SAVE_RECORDS;
    if (s_queue != NULL) (void)xQueueSend(s_queue, &msg, 0);
}

void Storage_RequestClearRecords(void)
{
    store_msg_t msg = STORE_MSG_CLEAR_RECORDS;
    if (s_queue != NULL) (void)xQueueSend(s_queue, &msg, 0);
}

void Storage_Task(void *argument)
{
    store_msg_t msg;
    (void)argument;

    for (;;)
    {
        if (xQueueReceive(s_queue, &msg, portMAX_DELAY) == pdTRUE)
        {
            switch (msg)
            {
                case STORE_MSG_SAVE_SETTINGS:
                    storage_save_settings();
                    break;

                case STORE_MSG_SAVE_RECORDS:
                    storage_save_records();
                    break;

                case STORE_MSG_CLEAR_RECORDS:
                    Data_ClearRecords();
                    storage_save_records();
                    break;

                default:
                    break;
            }
        }
    }
}
