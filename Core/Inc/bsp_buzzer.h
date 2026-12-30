#ifndef BSP_BUZZER_H
#define BSP_BUZZER_H

#include <stdint.h>
#include <stdbool.h>

void Buzzer_Init(void);
void Buzzer_On(void);
void Buzzer_Off(void);

/* 非阻塞蜂鸣：调用后立即返回，由 Buzzer_Poll 关断 */
void Buzzer_Beep(uint16_t ms);
void Buzzer_Poll(void);
bool Buzzer_IsBusy(void);

#endif /* BSP_BUZZER_H */
