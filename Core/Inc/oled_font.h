#ifndef OLED_FONT_H
#define OLED_FONT_H

#include <stdint.h>

#define OLED_ASCII_FIRST  0x20
#define OLED_ASCII_LAST   0x7E
#define OLED_ASCII_COUNT  (OLED_ASCII_LAST - OLED_ASCII_FIRST + 1)

/* ASCII 8x16 点阵，列优先：每列 2 字节（上 8 行 / 下 8 行） */
extern const uint8_t oled_font8x16[OLED_ASCII_COUNT][16];

typedef struct
{
    uint32_t code;      /* Unicode 码点 */
    uint8_t  data[32];  /* 16x16 点阵，列优先 */
} oled_cn_glyph_t;

extern const oled_cn_glyph_t oled_cn_font[];
extern const uint16_t oled_cn_font_count;

#endif /* OLED_FONT_H */
