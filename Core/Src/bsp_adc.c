#include "bsp_adc.h"
#include "main.h"
#include "stm32f1xx_hal.h"

static ADC_HandleTypeDef s_hadc;

void ADC_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC1_CLK_ENABLE();

    /* PA0 / PA1 模拟输入 */
    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* ADC 时钟 = PCLK2 / 6 = 12MHz（F103 上限 14MHz） */
    MODIFY_REG(RCC->CFGR, RCC_CFGR_ADCPRE, RCC_CFGR_ADCPRE_DIV6);

    s_hadc.Instance = ADC1;
    s_hadc.Init.ScanConvMode = ADC_SCAN_DISABLE;
    s_hadc.Init.ContinuousConvMode = DISABLE;
    s_hadc.Init.DiscontinuousConvMode = DISABLE;
    s_hadc.Init.NbrOfDiscConversion = 1;
    s_hadc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    s_hadc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    s_hadc.Init.NbrOfConversion = 1;

    if (HAL_ADC_Init(&s_hadc) != HAL_OK)
    {
        Error_Handler();
    }

    /* ADC 自校准，提升零点与增益精度 */
    (void)HAL_ADCEx_Calibration_Start(&s_hadc);
}

uint16_t ADC_ReadChannel(uint32_t channel)
{
    ADC_ChannelConfTypeDef cfg = {0};
    uint16_t samples[8];
    uint8_t  valid = 0;

    cfg.Channel = channel;
    cfg.Rank = ADC_REGULAR_RANK_1;
    cfg.SamplingTime = ADC_SAMPLETIME_55CYCLES_5;

    if (HAL_ADC_ConfigChannel(&s_hadc, &cfg) != HAL_OK)
    {
        return 0;
    }

    for (uint8_t i = 0; i < 8u; i++)
    {
        if (HAL_ADC_Start(&s_hadc) != HAL_OK) break;
        if (HAL_ADC_PollForConversion(&s_hadc, 5) != HAL_OK)
        {
            (void)HAL_ADC_Stop(&s_hadc);
            break;
        }
        samples[valid++] = (uint16_t)HAL_ADC_GetValue(&s_hadc);
        (void)HAL_ADC_Stop(&s_hadc);
    }

    if (valid == 0u) return 0;

    /* 去掉最大最小后取平均，抑制工频与随机噪声 */
    for (uint8_t i = 0; i < valid; i++)
    {
        for (uint8_t j = 0; j + 1u < valid - i; j++)
        {
            if (samples[j] > samples[j + 1u])
            {
                uint16_t t = samples[j];
                samples[j] = samples[j + 1u];
                samples[j + 1u] = t;
            }
        }
    }

    uint32_t sum = 0;
    uint8_t  start = (valid > 4u) ? 2u : 0u;
    uint8_t  end = (valid > 4u) ? (uint8_t)(valid - 2u) : valid;
    for (uint8_t i = start; i < end; i++) sum += samples[i];
    return (uint16_t)(sum / (end - start));
}

void ADC_ReadBoth(uint16_t *light, uint16_t *pot)
{
    if (light != NULL) *light = ADC_ReadChannel(ADC_CHANNEL_0);
    if (pot != NULL)   *pot = ADC_ReadChannel(ADC_CHANNEL_1);
}
