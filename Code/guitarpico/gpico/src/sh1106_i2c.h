/* sh1106_i2c.h - SH1106 1.3" OLED Display Driver (128x64) */

/*
   Copyright (c) 2024 Daniel Marks
   Modified for SH1106 1.3" OLED module with 4x4 keyboard

   SPDX-License-Identifier: BSD-3-Clause
*/

#ifndef __SH1106_I2C_H
#define __SH1106_I2C_H

#ifdef __cplusplus
extern "C"
{
#endif

/* SH1106 display dimensions - same logical resolution as SSD1306 */
#define SH1106_HEIGHT              64
#define SH1106_WIDTH               128

/* SH1106 has 132-column RAM, display is centered with 2-column offset */
#define SH1106_COLUMN_OFFSET       2

#define SH1106_I2C_ADDR            _u(0x3C)

/* I2C clock speed in kHz */
#define SH1106_I2C_CLK             400

#define sh1106_i2c_device &i2c1_inst

/* SH1106 commands */
#define SH1106_SET_LOW_COL_ADDR    _u(0x00)  /* 0x00-0x0F: lower column */
#define SH1106_SET_HIGH_COL_ADDR   _u(0x10)  /* 0x10-0x1F: upper column */
#define SH1106_SET_PUMP_VOLTAGE    _u(0x30)  /* 0x30-0x33: pump voltage */
#define SH1106_SET_DISP_START_LINE _u(0x40)  /* 0x40-0x7F: start line */
#define SH1106_SET_CONTRAST        _u(0x81)
#define SH1106_SET_SEG_REMAP       _u(0xA0)
#define SH1106_SET_ENTIRE_ON       _u(0xA4)
#define SH1106_SET_ALL_ON          _u(0xA5)
#define SH1106_SET_NORM_DISP       _u(0xA6)
#define SH1106_SET_INV_DISP        _u(0xA7)
#define SH1106_SET_MUX_RATIO       _u(0xA8)
#define SH1106_SET_DCDC_MODE       _u(0xAD)
#define SH1106_SET_DISP            _u(0xAE)  /* 0xAE=off, 0xAF=on */
#define SH1106_SET_PAGE_ADDR       _u(0xB0)  /* 0xB0-0xB7: page 0-7 */
#define SH1106_SET_COM_OUT_DIR     _u(0xC0)
#define SH1106_SET_DISP_OFFSET     _u(0xD3)
#define SH1106_SET_DISP_CLK_DIV    _u(0xD5)
#define SH1106_SET_PRECHARGE       _u(0xD9)
#define SH1106_SET_COM_PIN_CFG     _u(0xDA)
#define SH1106_SET_VCOM_DESEL      _u(0xDB)

#define SH1106_PAGE_HEIGHT         _u(8)
#define SH1106_NUM_PAGES           (SH1106_HEIGHT / SH1106_PAGE_HEIGHT)
#define SH1106_BUF_LEN             (SH1106_NUM_PAGES * SH1106_WIDTH)

/* I2C pin assignments - same as original module connector */
#define PICO_SH1106_I2C_SDA_PIN 10
#define PICO_SH1106_I2C_SCL_PIN 11

/* Public API - compatible interface with original SSD1306 driver */
void sh1106_Initialize(void);
void sh1106_WriteString(int16_t x, int16_t y, const char *str);
void sh1106_DrawLine(int x0, int y0, int x1, int y1, bool on);
void sh1106_SetPixel(int x, int y, bool on);
void sh1106_render(void);
void sh1106_Clear_Buffer(void);
void sh1106_Set_All_On(void);
void sh1106_Set_Entire_On(void);
void sh1106_Set_Inv_Disp(void);
void sh1106_Set_Norm_Disp(void);
void sh1106_Set_Contrast(uint8_t contrast);

void sh1106_set_cursor(uint8_t x, uint8_t y);
void sh1106_set_cursor_onoff(uint8_t on);
void sh1106_printchar(uint8_t ch);
void sh1106_printstring(const char *str);
void sh1106_update(void);

/* Draw a filled rectangle */
void sh1106_FillRect(int x, int y, int w, int h, bool on);
/* Draw a rectangle outline */
void sh1106_DrawRect(int x, int y, int w, int h, bool on);
/* Draw a horizontal line (optimized) */
void sh1106_DrawHLine(int x, int y, int w, bool on);
/* Draw a vertical line (optimized) */
void sh1106_DrawVLine(int x, int y, int h, bool on);

/* Access to raw frame buffer */
extern uint8_t sh1106_buf[];

#ifdef __cplusplus
}
#endif

#endif /* __SH1106_I2C_H */
