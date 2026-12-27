#include "voltmeter.h"
#include "ssd1306.h"
#include <stdio.h>

#define ADC_TIMEOUT_MS 10U

_Static_assert(VOLTMETER_VREF_MV > 0 && VOLTMETER_VREF_MV <= 3600,
               "Check the reference voltage in millivolts");

bool voltmeter_convert(uint32_t raw, VoltmeterReading *reading)
{
    if (reading == NULL || raw > VOLTMETER_ADC_MAX) {
        return false;
    }

    /* Round once at display precision. All products fit in 32 bits. */
    const uint32_t divisor = VOLTMETER_ADC_MAX * 10U;
    reading->centivolts = (uint16_t)((raw * VOLTMETER_VREF_MV + divisor / 2U) / divisor);
    reading->percent = (uint8_t)((raw * 100U + VOLTMETER_ADC_MAX / 2U) / VOLTMETER_ADC_MAX);
    return true;
}

static bool read_adc(ADC_HandleTypeDef *adc, uint32_t *raw)
{
    if (adc == NULL || HAL_ADC_Start(adc) != HAL_OK) {
        return false;
    }

    HAL_StatusTypeDef status = HAL_ADC_PollForConversion(adc, ADC_TIMEOUT_MS);
    if (status == HAL_OK) {
        *raw = HAL_ADC_GetValue(adc);
    }
    /* A timeout must still release the converter before the next attempt. */
    return HAL_ADC_Stop(adc) == HAL_OK && status == HAL_OK;
}

static void draw_reading(uint32_t raw, VoltmeterReading reading)
{
    char line[22]; /* 20 visible characters at x=4, plus room for the terminator */
    unsigned int cv = reading.centivolts;
    snprintf(line, sizeof line, "VOLT: %u.%02u V (%3u%%)",
             cv / 100U, cv % 100U, (unsigned int)reading.percent);
    ssd1306_SetCursor(4, 20);
    ssd1306_WriteString(line, 1);

    snprintf(line, sizeof line, "RAW ADC: %4u / %u",
             (unsigned int)raw, VOLTMETER_ADC_MAX);
    ssd1306_SetCursor(4, 32);
    ssd1306_WriteString(line, 1);
    ssd1306_DrawBar(4, 46, 120, 14, reading.percent);
}

VoltmeterStatus voltmeter_refresh(ADC_HandleTypeDef *adc, I2C_HandleTypeDef *i2c)
{
    if (ssd1306_Init(i2c) != HAL_OK) {
        return VOLTMETER_DISPLAY_ERROR;
    }

    uint32_t raw = 0;
    VoltmeterReading reading;
    bool valid = read_adc(adc, &raw) && voltmeter_convert(raw, &reading);

    /* Start with a blank frame so a fault cannot leave an old reading or bar. */
    ssd1306_Fill(0);
    ssd1306_SetCursor(4, 4);
    ssd1306_WriteString("ANALOG VOLTMETER", 1);
    if (valid) {
        draw_reading(raw, reading);
    } else {
        ssd1306_SetCursor(4, 24);
        ssd1306_WriteString("ADC ERROR", 1);
        ssd1306_SetCursor(4, 36);
        ssd1306_WriteString("RETRYING...", 1);
    }

    if (ssd1306_UpdateScreen() != HAL_OK) {
        return VOLTMETER_DISPLAY_ERROR;
    }
    return valid ? VOLTMETER_OK : VOLTMETER_ADC_ERROR;
}
