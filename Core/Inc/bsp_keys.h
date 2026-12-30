#ifndef BSP_KEYS_H
#define BSP_KEYS_H

#include <stdint.h>
#include <stdbool.h>
#include "FreeRTOS.h"
#include "queue.h"

typedef enum
{
    KEY_UP = 0,
    KEY_DOWN,
    KEY_OK,
    KEY_BACK,
    KEY_REC,
    KEY_COUNT
} key_id_t;

typedef enum
{
    KEY_EVT_SHORT = 0,   /* 短按：松开时产生 */
    KEY_EVT_LONG,        /* 长按：按住达到 KEY_LONG_MS 时产生 */
    KEY_EVT_REPEAT       /* 长按后的连发 */
} key_event_t;

typedef struct
{
    uint8_t key;   /* key_id_t */
    uint8_t evt;   /* key_event_t */
} key_msg_t;

void Keys_Init(void);
void Keys_Scan(void);                 /* 每 KEY_PERIOD_MS 调用一次 */
QueueHandle_t Keys_GetQueue(void);

#endif /* BSP_KEYS_H */
