#include "ssd1306.h"
#include <string.h>

static I2C_HandleTypeDef *oled_i2c;
static uint8_t buffer[SSD1306_WIDTH * SSD1306_HEIGHT / 8];
static uint8_t cur_x = 0;
static uint8_t cur_y = 0;

/* Compact 5x7 ASCII font (characters 32 ' ' through 90 'Z') */
static const uint8_t font5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* 32 ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* 33 '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* 34 '"' */
    {0x14,0x7F,0x14,0x7F,0x14}, /* 35 '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* 36 '$' */
    {0x23,0x13,0x08,0x64,0x62}, /* 37 '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* 38 '&' */
    {0x00,0x05,0x03,0x00,0x00}, /* 39 ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* 40 '(' */
    {0x00,0x41,0x22,0x1C,0x00}, /* 41 ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* 42 '*' */
    {0x08,0x08,0x3E,0x08,0x08}, /* 43 '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* 44 ',' */
    {0x08,0x08,0x08,0x08,0x08}, /* 45 '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* 46 '.' */
    {0x20,0x10,0x08,0x04,0x02}, /* 47 '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* 48 '0' */
    {0x00,0x42,0x7F,0x40,0x00}, /* 49 '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* 50 '2' */
    {0x21,0x41,0x45,0x4B,0x31}, /* 51 '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* 52 '4' */
    {0x27,0x45,0x45,0x45,0x39}, /* 53 '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 54 '6' */
    {0x01,0x71,0x09,0x05,0x03}, /* 55 '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* 56 '8' */
    {0x06,0x49,0x49,0x29,0x1E}, /* 57 '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* 58 ':' */
    {0x00,0x56,0x36,0x00,0x00}, /* 59 ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* 60 '<' */
    {0x14,0x14,0x14,0x14,0x14}, /* 61 '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* 62 '>' */
    {0x02,0x01,0x51,0x09,0x06}, /* 63 '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* 64 '@' */
    {0x7E,0x11,0x11,0x11,0x7E}, /* 65 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 66 'B' */
    {0x3E,0x41,0x41,0x41,0x22}, /* 67 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 68 'D' */
    {0x7F,0x49,0x49,0x49,0x41}, /* 69 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 70 'F' */
    {0x3E,0x41,0x49,0x49,0x7A}, /* 71 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 72 'H' */
    {0x00,0x41,0x7F,0x41,0x00}, /* 73 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 74 'J' */
    {0x7F,0x08,0x14,0x22,0x41}, /* 75 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 76 'L' */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* 77 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 78 'N' */
    {0x3E,0x41,0x41,0x41,0x3E}, /* 79 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 80 'P' */
    {0x3E,0x41,0x51,0x21,0x5E}, /* 81 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 82 'R' */
    {0x46,0x49,0x49,0x49,0x31}, /* 83 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 84 'T' */
    {0x3F,0x40,0x40,0x40,0x3F}, /* 85 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 86 'V' */
    {0x3F,0x40,0x38,0x40,0x3F}, /* 87 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 88 'X' */
    {0x07,0x08,0x70,0x08,0x07}, /* 89 'Y' */
    {0x61,0x51,0x49,0x45,0x43}  /* 90 'Z' */
};

#define OLED_COMMAND 0x00U
#define OLED_DATA    0x40U
#define OLED_TIMEOUT_MS 20U

static HAL_StatusTypeDef write_bytes(uint8_t control, uint8_t *data, uint16_t size)
{
    if (oled_i2c == NULL) {
        return HAL_ERROR;
    }
    HAL_StatusTypeDef status = HAL_I2C_Mem_Write(oled_i2c, SSD1306_I2C_ADDR, control,
                                                I2C_MEMADD_SIZE_8BIT, data, size,
                                                OLED_TIMEOUT_MS);
    if (status != HAL_OK) {
        /* A failed transfer may have left the controller on a partial page. */
        oled_i2c = NULL;
    }
    return status;
}

HAL_StatusTypeDef ssd1306_Init(I2C_HandleTypeDef *hi2c)
{
    if (hi2c == NULL) {
        return HAL_ERROR;
    }
    if (oled_i2c == hi2c) {
        return HAL_OK;
    }

    oled_i2c = hi2c;
    HAL_Delay(100);
    uint8_t setup[] = {
        0xAE,             /* Display off while clearing RAM */
        0x20, 0x02,       /* Page addressing */
        0xC8, 0xA1,       /* COM scan direction and segment remap */
        0xA8, 0x3F,       /* 64 multiplexed rows */
        0xD3, 0x00,       /* No display offset */
        0xD5, 0x80,       /* Clock divide */
        0xD9, 0xF1,       /* Pre-charge period */
        0xDA, 0x12,       /* COM pin configuration */
        0xDB, 0x40,       /* VCOMH */
        0x8D, 0x14,       /* Charge pump */
        0xA4, 0xA6        /* RAM display, normal polarity */
    };
    HAL_StatusTypeDef status = write_bytes(OLED_COMMAND, setup, sizeof setup);
    if (status != HAL_OK) {
        return status;
    }
    ssd1306_Fill(0);
    status = ssd1306_UpdateScreen();
    if (status != HAL_OK) {
        return status;
    }
    uint8_t on = 0xAF;
    return write_bytes(OLED_COMMAND, &on, 1);
}

void ssd1306_Fill(uint8_t color)
{
    memset(buffer, color ? 0xFF : 0x00, sizeof buffer);
}

void ssd1306_DrawPixel(uint8_t x, uint8_t y, uint8_t color)
{
    if (x >= SSD1306_WIDTH || y >= SSD1306_HEIGHT) {
        return;
    }
    uint8_t *cell = &buffer[x + (y / 8U) * SSD1306_WIDTH];
    uint8_t mask = (uint8_t)(1U << (y % 8U));
    if (color) {
        *cell |= mask;
    } else {
        *cell &= (uint8_t)~mask;
    }
}

void ssd1306_SetCursor(uint8_t x, uint8_t y)
{
    cur_x = x;
    cur_y = y;
}

void ssd1306_WriteString(const char *str, uint8_t color)
{
    if (str == NULL || cur_y + 7U > SSD1306_HEIGHT) {
        return;
    }
    while (*str && cur_x + 5U <= SSD1306_WIDTH) {
        unsigned char c = (unsigned char)*str++;
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        if (c < 32 || c > 90) c = ' ';

        for (uint8_t col = 0; col < 5; col++) {
            uint8_t line = font5x7[c - 32][col];
            for (uint8_t row = 0; row < 7; row++) {
                ssd1306_DrawPixel((uint8_t)(cur_x + col), (uint8_t)(cur_y + row),
                                  (line >> row) & 1U ? color : !color);
            }
        }
        cur_x += 6;
    }
}

void ssd1306_DrawBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t percent)
{
    if (w < 2U || h < 2U || x >= SSD1306_WIDTH || y >= SSD1306_HEIGHT) {
        return;
    }
    if (percent > 100) percent = 100;
    unsigned int fill = ((w - 2U) * percent) / 100U;

    /* Clip before narrowing coordinates so large rectangles cannot wrap. */
    for (unsigned int col = 0; col < w && x + col < SSD1306_WIDTH; col++) {
        for (unsigned int row = 0; row < h && y + row < SSD1306_HEIGHT; row++) {
            int border = row == 0 || row == h - 1U || col == 0 || col == w - 1U;
            ssd1306_DrawPixel((uint8_t)(x + col), (uint8_t)(y + row),
                              border || col <= fill);
        }
    }
}

HAL_StatusTypeDef ssd1306_UpdateScreen(void)
{
    for (uint8_t page = 0; page < SSD1306_HEIGHT / 8U; page++) {
        uint8_t address[] = { (uint8_t)(0xB0U + page), 0x00, 0x10 };
        HAL_StatusTypeDef status = write_bytes(OLED_COMMAND, address, sizeof address);
        if (status != HAL_OK) {
            return status;
        }
        status = write_bytes(OLED_DATA, &buffer[SSD1306_WIDTH * page], SSD1306_WIDTH);
        if (status != HAL_OK) {
            return status;
        }
    }
    return HAL_OK;
}
