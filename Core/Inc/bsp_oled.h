#ifndef BSP_OLED_H
#define BSP_OLED_H

#include <stdint.h>

#define OLED_WIDTH   128
#define OLED_HEIGHT  64

#define OLED_BLACK   0
#define OLED_WHITE   1

void OLED_Init(void);
void OLED_Clear(void);
void OLED_Flush(void);          /* 只刷新有变化的页，减少 I2C 占用 */
void OLED_FlushAll(void);

void OLED_SetPixel(uint8_t x, uint8_t y, uint8_t color);
void OLED_DrawHLine(uint8_t x, uint8_t y, uint8_t w, uint8_t color);
void OLED_DrawVLine(uint8_t x, uint8_t y, uint8_t h, uint8_t color);
void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);
void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);
void OLED_XorRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h);

/* 混合排版：ASCII 8x16，汉字 16x16；返回实际绘制宽度 */
uint16_t OLED_DrawUTF8(uint8_t x, uint8_t y, const char *s);
uint16_t OLED_TextWidthUTF8(const char *s);
void OLED_DrawUTF8Centered(uint8_t y, const char *s);
void OLED_DrawUTF8Right(uint8_t x_right, uint8_t y, const char *s);
void OLED_DrawTextf(uint8_t x, uint8_t y, const char *fmt, ...);

#endif /* BSP_OLED_H */
