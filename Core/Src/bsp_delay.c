#include "bsp_delay.h"
#include "stm32f1xx_hal.h"

void BSP_DelayInit(void)
{
    /* 使用 Cortex-M3 的 DWT 周期计数器实现微秒级延时 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void BSP_DelayUs(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000u);

    while ((DWT->CYCCNT - start) < ticks)
    {
        __NOP();
    }
}
