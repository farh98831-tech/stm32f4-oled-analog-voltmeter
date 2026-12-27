#include "voltmeter.h"
#include "ssd1306.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static ADC_HandleTypeDef adc;
static I2C_HandleTypeDef bus;
static struct {
    HAL_StatusTypeDef start, poll, stop;
    uint32_t raw;
    unsigned int starts, polls, reads, stops;
} conversion;

HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *handle)
{
    assert(handle == &adc);
    conversion.starts++;
    return conversion.start;
}

HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *handle, uint32_t timeout)
{
    assert(handle == &adc && timeout == 10 && conversion.start == HAL_OK);
    conversion.polls++;
    return conversion.poll;
}

uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *handle)
{
    assert(handle == &adc && conversion.poll == HAL_OK);
    conversion.reads++;
    return conversion.raw;
}

HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *handle)
{
    assert(handle == &adc && conversion.start == HAL_OK);
    conversion.stops++;
    return conversion.stop;
}

/* Simulate the controller's page RAM using only bytes sent over I2C. */
static uint8_t screen[8][128];
static unsigned int writes, fail_at, init_delays, pages;
static int page = -1;

void HAL_Delay(uint32_t ms)
{
    assert(ms == 100);
    init_delays++;
}

HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *handle, uint16_t address,
                                    uint16_t control, uint16_t address_size,
                                    uint8_t *data, uint16_t size, uint32_t timeout)
{
    assert(handle == &bus && address == 0x78 && address_size == I2C_MEMADD_SIZE_8BIT);
    assert(data && size && timeout > 0 && timeout <= 100);
    if (++writes == fail_at) return HAL_TIMEOUT;

    if (control == 0x40) {
        assert(page >= 0 && page < 8 && size == 128);
        assert((unsigned int)page == pages % 8);
        memcpy(screen[page], data, size);
        page = -1;
        pages++;
    } else {
        assert(control == 0);
        if (data[0] == 0xAE) {
            assert(size >= 3 && data[1] == 0x20 && data[2] == 0x02);
            page = -1;
            pages = 0;
        } else if (data[0] == 0xAF) {
            assert(size == 1 && pages == 8);
        } else {
            assert(page == -1 && size == 3 && data[1] == 0 && data[2] == 0x10);
            assert(data[0] >= 0xB0 && data[0] <= 0xB7);
            page = data[0] - 0xB0;
        }
    }
    return HAL_OK;
}

static bool pixel(unsigned int x, unsigned int y)
{
    return (screen[y / 8][x] & (1U << (y % 8))) != 0;
}

static void test_scaling(void)
{
    VoltmeterReading r = {0};
    assert(!voltmeter_convert(4096, &r));
    assert(!voltmeter_convert(UINT32_MAX, &r));
    assert(!voltmeter_convert(0, NULL));
    for (uint32_t raw = 0; raw <= 4095; raw++) {
        assert(voltmeter_convert(raw, &r));
        double fraction = raw / 4095.0;
        assert(r.centivolts == (unsigned int)(fraction * VOLTMETER_VREF_MV / 10.0 + 0.5));
        assert(r.percent == (unsigned int)(fraction * 100.0 + 0.5));
    }
    puts("PASS: all 4096 ADC codes and invalid inputs");
}

static void test_i2c_recovery(void)
{
    assert(ssd1306_Init(NULL) == HAL_ERROR);
    assert(ssd1306_UpdateScreen() == HAL_ERROR && writes == 0);
    /* Fail at every setup, clear and display-on transaction in turn. */
    for (unsigned int n = 1; n <= 18; n++) {
        fail_at = writes + n;
        assert(ssd1306_Init(&bus) == HAL_TIMEOUT);
        assert(writes == fail_at && ssd1306_UpdateScreen() == HAL_ERROR);
    }
    assert(voltmeter_refresh(&adc, &bus) == VOLTMETER_OK);
    for (unsigned int n = 1; n <= 16; n++) {
        unsigned int before = init_delays;
        fail_at = writes + n;
        assert(voltmeter_refresh(&adc, &bus) == VOLTMETER_DISPLAY_ERROR);
        assert(writes == fail_at && init_delays == before);
        assert(voltmeter_refresh(&adc, &bus) == VOLTMETER_OK);
        assert(init_delays == before + 1 && pages == 16);
    }
    puts("PASS: initialization and recovery at every I2C transfer boundary");
}

static void check_error_frame(void)
{
    assert(voltmeter_refresh(&adc, &bus) == VOLTMETER_ADC_ERROR);
    assert(pixel(4, 25)); /* A in ADC ERROR */
    for (unsigned int y = 46; y < 60; y++) {
        for (unsigned int x = 4; x < 124; x++) assert(!pixel(x, y));
    }
}

/* Render an independent text expectation through the same font driver. */
static void check_full_scale_text(void)
{
    uint8_t actual[8][128];
    memcpy(actual, screen, sizeof actual);
    char voltage[32];
    unsigned int cv = (VOLTMETER_VREF_MV + 5U) / 10U;
    snprintf(voltage, sizeof voltage, "VOLT: %u.%02u V (100%%)", cv / 100U, cv % 100U);

    ssd1306_Fill(0);
    ssd1306_SetCursor(4, 4);
    ssd1306_WriteString("ANALOG VOLTMETER", 1);
    ssd1306_SetCursor(4, 20);
    ssd1306_WriteString(voltage, 1);
    ssd1306_SetCursor(4, 32);
    ssd1306_WriteString("RAW ADC: 4095 / 4095", 1);
    ssd1306_DrawBar(4, 46, 120, 14, 100);
    assert(ssd1306_UpdateScreen() == HAL_OK);
    assert(memcmp(actual, screen, sizeof actual) == 0);
}

static void test_readings(void)
{
    memset(&conversion, 0, sizeof conversion);
    conversion.raw = 4095;
    assert(voltmeter_refresh(&adc, &bus) == VOLTMETER_OK);
    assert(conversion.reads == 1 && conversion.stops == 1);
    assert(pixel(122, 52)); /* Full bar */
    check_full_scale_text();

    conversion.start = HAL_BUSY;
    check_error_frame();
    assert(conversion.polls == 1 && conversion.stops == 1 && conversion.reads == 1);
    conversion.start = HAL_OK;
    conversion.poll = HAL_TIMEOUT;
    check_error_frame();
    assert(conversion.stops == 2 && conversion.reads == 1);
    conversion.poll = HAL_OK;
    conversion.stop = HAL_ERROR;
    check_error_frame();
    conversion.stop = HAL_OK;
    conversion.raw = 4096;
    check_error_frame();

    conversion.raw = 4095;
    assert(voltmeter_refresh(&adc, &bus) == VOLTMETER_OK);
    check_full_scale_text();
    conversion.raw = 2048;
    assert(voltmeter_refresh(&adc, &bus) == VOLTMETER_OK);
    assert(pixel(63, 52) && !pixel(64, 52)); /* 59 of 118 interior pixels */
    conversion.raw = 0;
    assert(voltmeter_refresh(&adc, &bus) == VOLTMETER_OK);
    assert(pixel(4, 52) && !pixel(5, 52) && pixel(123, 52));
    puts("PASS: ADC faults, stale display clearing, recovery and bar endpoints");
}

static void test_clipping(void)
{
    ssd1306_Fill(0);
    ssd1306_DrawBar(0, 0, 1, 40, 100);
    ssd1306_DrawBar(255, 255, 20, 10, 100);
    ssd1306_SetCursor(255, 255);
    ssd1306_WriteString("ABC", 1);
    ssd1306_SetCursor(0, 0);
    ssd1306_WriteString(NULL, 1);
    ssd1306_DrawPixel(128, 64, 1);
    ssd1306_DrawBar(126, 62, 255, 255, 255);
    assert(ssd1306_UpdateScreen() == HAL_OK);
    for (unsigned int y = 0; y < 64; y++) {
        for (unsigned int x = 0; x < 128; x++) {
            assert(pixel(x, y) == (x >= 126 && y >= 62));
        }
    }
    puts("PASS: clipped and out-of-range drawing");
}

int main(void)
{
    test_scaling();
    test_i2c_recovery();
    test_readings();
    test_clipping();
    return 0;
}
