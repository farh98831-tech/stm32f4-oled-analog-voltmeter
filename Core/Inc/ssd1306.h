#ifndef SSD1306_H
#define SSD1306_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

#define SSD1306_I2C_ADDR   (0x3C << 1)
#define SSD1306_WIDTH      128
#define SSD1306_HEIGHT     64

/* Idempotent for the active bus. A failed transfer requires a new init. */
HAL_StatusTypeDef ssd1306_Init(I2C_HandleTypeDef *hi2c);
void ssd1306_Fill(uint8_t color);
void ssd1306_DrawPixel(uint8_t x, uint8_t y, uint8_t color);
void ssd1306_SetCursor(uint8_t x, uint8_t y);
void ssd1306_WriteString(const char *str, uint8_t color);
void ssd1306_DrawBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t percent);
HAL_StatusTypeDef ssd1306_UpdateScreen(void);

#endif
