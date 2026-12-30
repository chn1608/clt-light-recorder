#include "bsp_buzzer.h"
#include "main.h"
#include "stm32f1xx_hal.h"

/* 蜂鸣器模块为低电平触发；上电默认关闭 */
static uint32_t s_off_tick = 0;
static bool     s_busy = false;

void Buzzer_Init(void)
{
    Buzzer_Off();
    s_busy = false;
}

void Buzzer_On(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
}

void Buzzer_Off(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
    s_busy = false;
}

void Buzzer_Beep(uint16_t ms)
{
    if (ms == 0) return;
    Buzzer_On();
    s_busy = true;
    s_off_tick = HAL_GetTick() + ms;
}

void Buzzer_Poll(void)
{
    if (s_busy && (int32_t)(HAL_GetTick() - s_off_tick) >= 0)
    {
        Buzzer_Off();
    }
}

bool Buzzer_IsBusy(void)
{
    return s_busy;
}
