#ifndef VOLTMETER_H
#define VOLTMETER_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32f4xx_hal.h"

/* Override with the measured reference in millivolts at build time. */
#ifndef VOLTMETER_VREF_MV
#define VOLTMETER_VREF_MV 3300U
#endif

#define VOLTMETER_ADC_MAX 4095U

typedef struct {
    uint16_t centivolts;
    uint8_t percent;
} VoltmeterReading;

typedef enum {
    VOLTMETER_OK,
    VOLTMETER_ADC_ERROR,
    VOLTMETER_DISPLAY_ERROR
} VoltmeterStatus;

bool voltmeter_convert(uint32_t raw, VoltmeterReading *reading);

/* One blocking update of the single display. Retry after a display error. */
VoltmeterStatus voltmeter_refresh(ADC_HandleTypeDef *adc, I2C_HandleTypeDef *i2c);

#endif
