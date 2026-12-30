#include "bsp_oled.h"
#include "oled_font.h"
#include "main.h"
#include "stm32f1xx_hal.h"
#include "bsp_delay.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

#define OLED_I2C_ADDR   0x78u

static uint8_t s_fb[8][OLED_WIDTH];
static uint8_t s_shadow[8][OLED_WIDTH];

/* ---------------- 软件 I2C（PB8=SCL, PB9=SDA，开漏输出） ---------------- */
#define SCL_H()  HAL_GPIO_WritePin(OLED_SCL_GPIO_Port, OLED_SCL_Pin, GPIO_PIN_SET)
#define SCL_L()  HAL_GPIO_WritePin(OLED_SCL_GPIO_Port, OLED_SCL_Pin, GPIO_PIN_RESET)
#define SDA_H()  HAL_GPIO_WritePin(OLED_SDA_GPIO_Port, OLED_SDA_Pin, GPIO_PIN_SET)
#define SDA_L()  HAL_GPIO_WritePin(OLED_SDA_GPIO_Port, OLED_SDA_Pin, GPIO_PIN_RESET)

static void i2c_delay(void)
{
    BSP_DelayUs(1);
}

static void i2c_start(void)
{
    SDA_H(); SCL_H(); i2c_delay();
    SDA_L(); i2c_delay();
    SCL_L(); i2c_delay();
}

static void i2c_stop(void)
{
    SDA_L(); i2c_delay();
    SCL_H(); i2c_delay();
    SDA_H(); i2c_delay();
}

static void i2c_send_byte(uint8_t byte)
{
    for (uint8_t i = 0; i < 8u; i++)
    {
        if (byte & 0x80u) SDA_H(); else SDA_L();
        i2c_delay();
        SCL_H(); i2c_delay();
        SCL_L(); i2c_delay();
        byte <<= 1;
    }

    /* 第 9 个时钟：不处理 ACK */
    SDA_H(); i2c_delay();
    SCL_H(); i2c_delay();
    SCL_L(); i2c_delay();
}

static void oled_write_command(uint8_t cmd)
{
    i2c_start();
    i2c_send_byte(OLED_I2C_ADDR);
    i2c_send_byte(0x00);
    i2c_send_byte(cmd);
    i2c_stop();
}

static void oled_write_page(uint8_t page)
{
    oled_write_command((uint8_t)(0xB0u | page));
    oled_write_command(0x00);
    oled_write_command(0x10);

    i2c_start();
    i2c_send_byte(OLED_I2C_ADDR);
    i2c_send_byte(0x40);
    for (uint8_t i = 0; i < OLED_WIDTH; i++)
    {
        i2c_send_byte(s_fb[page][i]);
    }
    i2c_stop();
}

void OLED_Init(void)
{
    HAL_Delay(80);

    oled_write_command(0xAE);   /* 关闭显示 */

    oled_write_command(0xD5);   /* 时钟分频 */
    oled_write_command(0x80);

    oled_write_command(0xA8);   /* 多路复用 64 */
    oled_write_command(0x3F);

    oled_write_command(0xD3);   /* 显示偏移 */
    oled_write_command(0x00);

    oled_write_command(0x40);   /* 起始行 */
    oled_write_command(0xA1);   /* 左右方向 */
    oled_write_command(0xC8);   /* 上下方向 */

    oled_write_command(0xDA);   /* COM 引脚配置 */
    oled_write_command(0x12);

    oled_write_command(0x81);   /* 对比度 */
    oled_write_command(0xCF);

    oled_write_command(0xD9);   /* 预充电 */
    oled_write_command(0xF1);

    oled_write_command(0xDB);   /* VCOMH */
    oled_write_command(0x30);

    oled_write_command(0xA4);   /* 全局显示开启 */
    oled_write_command(0xA6);   /* 正常显示 */

    oled_write_command(0x8D);   /* 电荷泵 */
    oled_write_command(0x14);

    oled_write_command(0xAF);   /* 开显示 */

    memset(s_fb, 0, sizeof(s_fb));
    memset(s_shadow, 0, sizeof(s_shadow));
    OLED_FlushAll();
}

void OLED_Clear(void)
{
    memset(s_fb, 0, sizeof(s_fb));
}

void OLED_Flush(void)
{
    for (uint8_t page = 0; page < 8u; page++)
    {
        if (memcmp(s_fb[page], s_shadow[page], OLED_WIDTH) != 0)
        {
            oled_write_page(page);
            memcpy(s_shadow[page], s_fb[page], OLED_WIDTH);
        }
    }
}

void OLED_FlushAll(void)
{
    for (uint8_t page = 0; page < 8u; page++)
    {
        oled_write_page(page);
        memcpy(s_shadow[page], s_fb[page], OLED_WIDTH);
    }
}

void OLED_SetPixel(uint8_t x, uint8_t y, uint8_t color)
{
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT) return;

    if (color)
        s_fb[y >> 3][x] |= (uint8_t)(1u << (y & 7u));
    else
        s_fb[y >> 3][x] &= (uint8_t)~(1u << (y & 7u));
}

void OLED_DrawHLine(uint8_t x, uint8_t y, uint8_t w, uint8_t color)
{
    for (uint8_t i = 0; i < w; i++) OLED_SetPixel((uint8_t)(x + i), y, color);
}

void OLED_DrawVLine(uint8_t x, uint8_t y, uint8_t h, uint8_t color)
{
    for (uint8_t i = 0; i < h; i++) OLED_SetPixel(x, (uint8_t)(y + i), color);
}

void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    if (w == 0u || h == 0u) return;
    OLED_DrawHLine(x, y, w, color);
    OLED_DrawHLine(x, (uint8_t)(y + h - 1u), w, color);
    OLED_DrawVLine(x, y, h, color);
    OLED_DrawVLine((uint8_t)(x + w - 1u), y, h, color);
}

void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    if (w == 0u || h == 0u) return;
    for (uint8_t j = 0; j < h; j++)
    {
        OLED_DrawHLine(x, (uint8_t)(y + j), w, color);
    }
}

void OLED_XorRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    for (uint8_t j = 0; j < h; j++)
    {
        for (uint8_t i = 0; i < w; i++)
        {
            uint8_t px = (uint8_t)(x + i);
            uint8_t py = (uint8_t)(y + j);
            if (px < OLED_WIDTH && py < OLED_HEIGHT)
            {
                s_fb[py >> 3][px] ^= (uint8_t)(1u << (py & 7u));
            }
        }
    }
}

static void oled_draw_glyph8(uint8_t x, uint8_t y, const uint8_t *glyph)
{
    for (uint8_t col = 0; col < 8u; col++)
    {
        /* ASCII 字模：前 8 字节是上页，后 8 字节是下页 */
        uint8_t top = glyph[col];
        uint8_t bot = glyph[col + 8u];
        for (uint8_t row = 0; row < 8u; row++)
        {
            if (top & (1u << row)) OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + row), OLED_WHITE);
            if (bot & (1u << row)) OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + 8u + row), OLED_WHITE);
        }
    }
}

static void oled_draw_glyph16(uint8_t x, uint8_t y, const uint8_t *glyph)
{
    for (uint8_t col = 0; col < 16u; col++)
    {
        uint8_t top = glyph[col * 2u];
        uint8_t bot = glyph[col * 2u + 1u];
        for (uint8_t row = 0; row < 8u; row++)
        {
            if (top & (1u << row)) OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + row), OLED_WHITE);
            if (bot & (1u << row)) OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + 8u + row), OLED_WHITE);
        }
    }
}

static const uint8_t *oled_find_cn(uint32_t code)
{
    for (uint16_t i = 0; i < oled_cn_font_count; i++)
    {
        if (oled_cn_font[i].code == code)
        {
            return oled_cn_font[i].data;
        }
    }
    return NULL;
}

/* 解码一个 UTF-8 字符，返回码点并移动指针 */
static uint32_t utf8_next(const char **pp)
{
    const uint8_t *p = (const uint8_t *)*pp;
    uint32_t code;

    if (*p < 0x80u)
    {
        code = *p;
        p += 1;
    }
    else if ((*p & 0xE0u) == 0xC0u)
    {
        code = ((uint32_t)(p[0] & 0x1Fu) << 6) | (uint32_t)(p[1] & 0x3Fu);
        p += 2;
    }
    else if ((*p & 0xF0u) == 0xE0u)
    {
        code = ((uint32_t)(p[0] & 0x0Fu) << 12) |
               ((uint32_t)(p[1] & 0x3Fu) << 6) |
               (uint32_t)(p[2] & 0x3Fu);
        p += 3;
    }
    else if ((*p & 0xF8u) == 0xF0u)
    {
        code = ((uint32_t)(p[0] & 0x07u) << 18) |
               ((uint32_t)(p[1] & 0x3Fu) << 12) |
               ((uint32_t)(p[2] & 0x3Fu) << 6) |
               (uint32_t)(p[3] & 0x3Fu);
        p += 4;
    }
    else
    {
        code = '?';
        p += 1;
    }

    *pp = (const char *)p;
    return code;
}

uint16_t OLED_DrawUTF8(uint8_t x, uint8_t y, const char *s)
{
    uint8_t start_x = x;
    const char *p = s;

    if (s == NULL) return 0;

    while (*p != '\0')
    {
        if (*p == '\n')
        {
            p++;
            x = start_x;
            y = (uint8_t)(y + 16u);
            continue;
        }

        uint32_t code = utf8_next(&p);
        uint8_t width = (code < 0x80u) ? 8u : 16u;

        if ((uint16_t)x + width > OLED_WIDTH || (uint16_t)y + 16u > OLED_HEIGHT)
        {
            break;
        }

        if (code < 0x80u)
        {
            if (code >= 0x20u && code <= 0x7Eu)
            {
                oled_draw_glyph8(x, y, oled_font8x16[code - 0x20u]);
            }
            else
            {
                OLED_DrawRect(x, y, 8, 16, OLED_WHITE);
            }
        }
        else
        {
            const uint8_t *g = oled_find_cn(code);
            if (g != NULL)
            {
                oled_draw_glyph16(x, y, g);
            }
            else
            {
                /* 缺字时画方框，便于发现字库遗漏 */
                OLED_DrawRect(x, y, 16, 16, OLED_WHITE);
            }
        }

        x = (uint8_t)(x + width);
    }

    return (uint16_t)(x - start_x);
}

uint16_t OLED_TextWidthUTF8(const char *s)
{
    uint16_t w = 0;
    const char *p = s;

    if (s == NULL) return 0;

    while (*p != '\0')
    {
        if (*p == '\n') break;
        uint32_t code = utf8_next(&p);
        w = (uint16_t)(w + ((code < 0x80u) ? 8u : 16u));
    }
    return w;
}

void OLED_DrawUTF8Centered(uint8_t y, const char *s)
{
    uint16_t w = OLED_TextWidthUTF8(s);
    uint8_t x = (w >= OLED_WIDTH) ? 0u : (uint8_t)((OLED_WIDTH - w) / 2u);
    (void)OLED_DrawUTF8(x, y, s);
}

void OLED_DrawUTF8Right(uint8_t x_right, uint8_t y, const char *s)
{
    uint16_t w = OLED_TextWidthUTF8(s);
    if (w > x_right) w = x_right;
    (void)OLED_DrawUTF8((uint8_t)(x_right - w), y, s);
}

void OLED_DrawTextf(uint8_t x, uint8_t y, const char *fmt, ...)
{
    char buf[80];
    va_list ap;
    va_start(ap, fmt);
    (void)vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    (void)OLED_DrawUTF8(x, y, buf);
}
