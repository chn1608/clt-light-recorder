#include "bsp_keys.h"
#include "main.h"
#include "stm32f1xx_hal.h"
#include "bsp_buzzer.h"
#include "app_config.h"
#include <string.h>

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
} key_hw_t;

static const key_hw_t s_hw[KEY_COUNT] =
{
    { KEY_UP_GPIO_Port,   KEY_UP_Pin   },
    { KEY_DOWN_GPIO_Port, KEY_DOWN_Pin },
    { KEY_OK_GPIO_Port,   KEY_OK_Pin   },
    { KEY_BACK_GPIO_Port, KEY_BACK_Pin },
    { KEY_REC_GPIO_Port,  KEY_REC_Pin  },
};

typedef struct
{
    uint8_t  raw;          /* 已去抖的原始电平：1=按下 */
    uint8_t  stable;       /* 稳定状态 */
    uint8_t  debounce;
    uint32_t press_tick;
    uint32_t repeat_tick;
    bool     long_sent;
} key_state_t;

static key_state_t s_state[KEY_COUNT];
static QueueHandle_t s_queue = NULL;

static bool key_pressed(uint8_t idx)
{
    return HAL_GPIO_ReadPin(s_hw[idx].port, s_hw[idx].pin) == GPIO_PIN_RESET;
}

static void key_post(uint8_t idx, uint8_t evt)
{
    key_msg_t msg;
    msg.key = idx;
    msg.evt = evt;
    if (s_queue != NULL)
    {
        (void)xQueueSend(s_queue, &msg, 0);
    }
}

void Keys_Init(void)
{
    memset(s_state, 0, sizeof(s_state));
    if (s_queue == NULL)
    {
        s_queue = xQueueCreate(16, sizeof(key_msg_t));
    }
    for (uint8_t i = 0; i < KEY_COUNT; i++)
    {
        s_state[i].raw = key_pressed(i) ? 1u : 0u;
        s_state[i].stable = s_state[i].raw;
    }
}

void Keys_Scan(void)
{
    uint32_t now = HAL_GetTick();

    for (uint8_t i = 0; i < KEY_COUNT; i++)
    {
        key_state_t *st = &s_state[i];
        uint8_t raw = key_pressed(i) ? 1u : 0u;

        /* 20ms 去抖 */
        if (raw != st->raw)
        {
            st->raw = raw;
            st->debounce = 0;
        }
        else if (st->debounce < 3u)
        {
            st->debounce++;
        }

        if (st->debounce >= 2u && st->stable != st->raw)
        {
            st->stable = st->raw;

            if (st->stable)
            {
                /* 按下：等待松开或长按 */
                st->press_tick = now;
                st->long_sent = false;
                Buzzer_Beep(10);
            }
            else
            {
                /* 松开：未触发长按则视为短按 */
                if (!st->long_sent)
                {
                    key_post(i, KEY_EVT_SHORT);
                    Buzzer_Beep(12);
                }
            }
        }

        if (st->stable)
        {
            if (!st->long_sent && (now - st->press_tick) >= KEY_LONG_MS)
            {
                st->long_sent = true;
                st->repeat_tick = now + 300u;
                key_post(i, KEY_EVT_LONG);
                Buzzer_Beep(25);
            }
            else if (st->long_sent && (int32_t)(now - st->repeat_tick) >= 0)
            {
                st->repeat_tick = now + KEY_REPEAT_MS;
                key_post(i, KEY_EVT_REPEAT);
            }
        }
    }
}

QueueHandle_t Keys_GetQueue(void)
{
    return s_queue;
}
