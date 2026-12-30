#ifndef BSP_ADC_H
#define BSP_ADC_H

#include <stdint.h>

void ADC_Init(void);
uint16_t ADC_ReadChannel(uint32_t channel);
void ADC_ReadBoth(uint16_t *light, uint16_t *pot);

#endif /* BSP_ADC_H */
