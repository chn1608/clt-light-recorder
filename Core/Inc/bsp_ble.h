#ifndef BSP_BLE_H
#define BSP_BLE_H

#include <stdint.h>
#include <stdbool.h>

/* ATK-BLE02 / ATK-MW579 串口透传，USART2: PA2=TX, PA3=RX, 115200 8N1 */
void Ble_Init(void);
void Ble_Task(void *argument);

/* 供记录任务把同一套图像点协议同时发给 BLE（USART2） */
void Ble_SendLine(const char *s);

#endif /* BSP_BLE_H */
