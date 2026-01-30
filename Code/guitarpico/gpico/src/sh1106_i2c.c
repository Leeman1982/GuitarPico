/* sh1106_i2c.c - SH1106 1.3" OLED Display Driver */

/*
   Copyright (c) 2024 Daniel Marks
   Based on Raspberry Pi Pico SSD1306 example, adapted for SH1106.
   SPDX-License-Identifier: BSD-3-Clause

   The SH1106 differs from SSD1306:
   - Page-based addressing only (no horizontal addressing mode)
   - 132-column internal RAM with 2-column offset for 128-pixel display
   - Rendering must be done page by page
*/

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "pico/stdlib.h"
#include "pico/binary_info.h"
#include "hardware/i2c.h"

#include "sh1106_i2c.h"
#include "ssd1306_font.h"

static uint8_t sh1106_modified = 0;
static uint8_t sh1106_cursor_x = 0;
static uint8_t sh1106_cursor_y = 0;
static uint8_t sh1106_cursor_on = 0;
static uint8_t sh1106_cursor_painted = 0;
uint8_t sh1106_buf[SH1106_BUF_LEN];

/* Send a single command byte to SH1106 */
static void sh1106_send_cmd(uint8_t cmd)
{
    uint8_t buf[2] = {0x00, cmd};
    i2c_write_blocking(sh1106_i2c_device, SH1106_I2C_ADDR, buf, 2, false);
}

/* Send a list of command bytes */
static void sh1106_send_cmd_list(const uint8_t *cmds, int num)
{
    for (int i = 0; i < num; i++)
        sh1106_send_cmd(cmds[i]);
}

/* Send a page of data to the SH1106.
   SH1106 uses page addressing - must set page and column before each page write. */
static void sh1106_send_page(uint8_t page, const uint8_t *data, int len)
{
    /* Set page address */
    sh1106_send_cmd(SH1106_SET_PAGE_ADDR | (page & 0x07));

    /* Set column address with 2-pixel offset for SH1106 */
    uint8_t col = SH1106_COLUMN_OFFSET;
    sh1106_send_cmd(SH1106_SET_LOW_COL_ADDR | (col & 0x0F));
    sh1106_send_cmd(SH1106_SET_HIGH_COL_ADDR | ((col >> 4) & 0x0F));

    /* Send data with 0x40 control byte prefix */
    uint8_t *temp_buf = (uint8_t *)malloc(len + 1);
    if (temp_buf)
    {
        temp_buf[0] = 0x40;
        memcpy(temp_buf + 1, data, len);
        i2c_write_blocking(sh1106_i2c_device, SH1106_I2C_ADDR, temp_buf, len + 1, false);
        free(temp_buf);
    }
}

/* Initialize the SH1106 display */
static void sh1106_hw_init(void)
{
    uint8_t cmds[] = {
        SH1106_SET_DISP,                    /* Display off */
        SH1106_SET_DISP_CLK_DIV, 0x80,      /* Clock divide ratio / oscillator freq */
        SH1106_SET_MUX_RATIO, SH1106_HEIGHT - 1, /* Multiplex ratio = 63 */
        SH1106_SET_DISP_OFFSET, 0x00,       /* Display offset = 0 */
        SH1106_SET_DISP_START_LINE | 0x00,   /* Start line = 0 */
        SH1106_SET_DCDC_MODE, 0x8B,         /* DC-DC converter on */
        SH1106_SET_SEG_REMAP | 0x01,        /* Segment remap: column 127 -> SEG0 */
        SH1106_SET_COM_OUT_DIR | 0x08,      /* COM scan direction: remapped */
        SH1106_SET_COM_PIN_CFG, 0x12,       /* COM pins config for 128x64 */
        SH1106_SET_CONTRAST, 0x80,          /* Contrast = 128 */
        SH1106_SET_PRECHARGE, 0x1F,         /* Pre-charge period */
        SH1106_SET_VCOM_DESEL, 0x40,        /* VCOMH deselect level */
        SH1106_SET_ENTIRE_ON,               /* Entire display follows RAM */
        SH1106_SET_NORM_DISP,               /* Normal display (not inverted) */
        SH1106_SET_DISP | 0x01,             /* Display on */
    };
    sh1106_send_cmd_list(cmds, sizeof(cmds));
}

/* Render the full frame buffer to the display, page by page */
static void sh1106_render_full(void)
{
    for (uint8_t page = 0; page < SH1106_NUM_PAGES; page++)
    {
        sh1106_send_page(page, &sh1106_buf[page * SH1106_WIDTH], SH1106_WIDTH);
    }
}

/* Set a pixel in the frame buffer */
static void sh1106_set_pixel_buf(int x, int y, bool on)
{
    if (x < 0 || x >= SH1106_WIDTH || y < 0 || y >= SH1106_HEIGHT)
        return;

    int byte_idx = (y / 8) * SH1106_WIDTH + x;
    if (on)
        sh1106_buf[byte_idx] |= (1 << (y % 8));
    else
        sh1106_buf[byte_idx] &= ~(1 << (y % 8));
}

/* Bresenham's line algorithm */
static void sh1106_draw_line_buf(int x0, int y0, int x1, int y1, bool on)
{
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    while (true)
    {
        sh1106_set_pixel_buf(x0, y0, on);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static inline int GetFontIndex(uint8_t ch)
{
    return (ch <= '~') ? ch : 0;
}

static void InvertBlock(uint8_t *buf, int16_t x, int16_t y)
{
    if (x > (SH1106_WIDTH / 8 - 1) || y > (SH1106_HEIGHT / 8 - 1))
        return;
    int fb_idx = y * 128 + x * 8;
    for (int i = 0; i < 8; i++)
        buf[fb_idx++] ^= 0xFF;
}

static void InvertCursor(void)
{
    if (sh1106_cursor_on)
    {
        InvertBlock(sh1106_buf, sh1106_cursor_x, sh1106_cursor_y);
        sh1106_cursor_painted = 1;
    }
}

static void sh1106_remove_cursor(void)
{
    if (sh1106_cursor_painted)
    {
        InvertCursor();
        sh1106_cursor_painted = 0;
    }
}

static void WriteChar(uint8_t *buf, int16_t x, int16_t y, uint8_t ch)
{
    if (x > (SH1106_WIDTH / 8 - 1) || y > (SH1106_HEIGHT / 8 - 1))
        return;

    int idx = GetFontIndex(ch) * 8;
    int fb_idx = y * 128 + x * 8;

    for (int i = 0; i < 8; i++)
        buf[fb_idx++] = font68[idx + i];
}

static void WriteCharAtCursor(uint8_t *buf, uint8_t ch)
{
    sh1106_remove_cursor();
    WriteChar(buf, sh1106_cursor_x, sh1106_cursor_y, ch);
    if (sh1106_cursor_x >= (SH1106_WIDTH / 8 - 1))
    {
        sh1106_cursor_x = 0;
        if (sh1106_cursor_y < (SH1106_HEIGHT / 8 - 1))
            sh1106_cursor_y++;
    }
    else
        sh1106_cursor_x++;
}

static void WriteStringAtCursor(uint8_t *buf, const char *str)
{
    while (*str)
        WriteCharAtCursor(buf, *str++);
}

static void WriteString(uint8_t *buf, int16_t x, int16_t y, const char *str)
{
    if (x > (SH1106_WIDTH / 8 - 1) || y > (SH1106_HEIGHT / 8 - 1))
        return;
    while (*str)
    {
        WriteChar(buf, x, y, *str++);
        if (x < (SH1106_WIDTH / 8 - 1))
            x++;
    }
}

/* ---- Public API ---- */

void sh1106_WriteString(int16_t x, int16_t y, const char *str)
{
    sh1106_remove_cursor();
    WriteString(sh1106_buf, x, y, str);
    sh1106_modified = 1;
}

void sh1106_SetPixel(int x, int y, bool on)
{
    sh1106_remove_cursor();
    sh1106_set_pixel_buf(x, y, on);
    sh1106_modified = 1;
}

void sh1106_DrawLine(int x0, int y0, int x1, int y1, bool on)
{
    sh1106_remove_cursor();
    sh1106_draw_line_buf(x0, y0, x1, y1, on);
    sh1106_modified = 1;
}

void sh1106_DrawHLine(int x, int y, int w, bool on)
{
    for (int i = 0; i < w; i++)
        sh1106_set_pixel_buf(x + i, y, on);
    sh1106_modified = 1;
}

void sh1106_DrawVLine(int x, int y, int h, bool on)
{
    for (int i = 0; i < h; i++)
        sh1106_set_pixel_buf(x, y + i, on);
    sh1106_modified = 1;
}

void sh1106_DrawRect(int x, int y, int w, int h, bool on)
{
    sh1106_DrawHLine(x, y, w, on);
    sh1106_DrawHLine(x, y + h - 1, w, on);
    sh1106_DrawVLine(x, y, h, on);
    sh1106_DrawVLine(x + w - 1, y, h, on);
}

void sh1106_FillRect(int x, int y, int w, int h, bool on)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            sh1106_set_pixel_buf(x + i, y + j, on);
    sh1106_modified = 1;
}

void sh1106_set_cursor(uint8_t x, uint8_t y)
{
    sh1106_remove_cursor();
    if ((sh1106_cursor_x != x) || (sh1106_cursor_y != y))
    {
        sh1106_cursor_x = x;
        sh1106_cursor_y = y;
        sh1106_modified = 1;
    }
}

void sh1106_set_cursor_onoff(uint8_t on)
{
    sh1106_remove_cursor();
    if (sh1106_cursor_on != on)
    {
        sh1106_cursor_on = on;
        sh1106_modified = 1;
    }
}

void sh1106_printchar(uint8_t ch)
{
    WriteCharAtCursor(sh1106_buf, ch);
    sh1106_modified = 1;
}

void sh1106_printstring(const char *str)
{
    WriteStringAtCursor(sh1106_buf, str);
    sh1106_modified = 1;
}

void sh1106_render(void)
{
    InvertCursor();
    sh1106_render_full();
    sh1106_modified = 0;
}

void sh1106_update(void)
{
    if (sh1106_modified)
        sh1106_render();
}

void sh1106_Clear_Buffer(void)
{
    memset(sh1106_buf, 0, SH1106_BUF_LEN);
    sh1106_modified = 1;
    sh1106_cursor_painted = 0;
}

void sh1106_Initialize(void)
{
    i2c_init(sh1106_i2c_device, SH1106_I2C_CLK * 1000);
    gpio_set_function(PICO_SH1106_I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(PICO_SH1106_I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(PICO_SH1106_I2C_SDA_PIN);
    gpio_pull_up(PICO_SH1106_I2C_SCL_PIN);
    sh1106_hw_init();
    sh1106_Clear_Buffer();
    sh1106_render();
}

void sh1106_Set_All_On(void)
{
    sh1106_send_cmd(SH1106_SET_ALL_ON);
}

void sh1106_Set_Entire_On(void)
{
    sh1106_send_cmd(SH1106_SET_ENTIRE_ON);
}

void sh1106_Set_Inv_Disp(void)
{
    sh1106_send_cmd(SH1106_SET_INV_DISP);
}

void sh1106_Set_Norm_Disp(void)
{
    sh1106_send_cmd(SH1106_SET_NORM_DISP);
}

void sh1106_Set_Contrast(uint8_t contrast)
{
    sh1106_send_cmd(SH1106_SET_CONTRAST);
    sh1106_send_cmd(contrast);
}
