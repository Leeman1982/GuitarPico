/* guitarpico.h */

/*
   Copyright (c) 2024 Daniel Marks

  This software is provided 'as-is', without any express or implied
  warranty. In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/

#ifndef _GUITARPICO_H
#define _GUITARPICO_H

#include "pico.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/clocks.h"
#include "hardware/pio.h"
#include "hardware/pwm.h"
#include "hardware/adc.h"
#include "hardware/dma.h"
#include "hardware/timer.h"
#include "hardware/sync.h"
#include "hardware/flash.h"

#define DMB() __dmb()

/* DAC output (PWM weighted) */
#define DAC_PWM_B3 15
#define DAC_PWM_B2 14
#define DAC_PWM_B1 13
#define DAC_PWM_B0 12

#define DAC_PWM_WRAP_VALUE 0x400

/* ADC inputs */
#define ADC_AUDIO_IN 26
#define ADC_CONTROL_IN 27
#define ADC_MAX_VALUE 4096
#define ADC_PREC_VALUE 16384

/* ADC mux select lines */
#define GPIO_ADC_SEL0 16
#define GPIO_ADC_SEL1 17
#define GPIO_ADC_SEL2 18

/* 4x4 Matrix Keyboard GPIO assignments
   Module connector: R4,R3,R2,R1,C4,C3,C2,C1,SDA,SCL,VCC,GND
   Row pins driven as active-low outputs
   Column pins read as inputs with pull-ups */
#define GPIO_MATRIX_ROW0 19
#define GPIO_MATRIX_ROW1 20
#define GPIO_MATRIX_ROW2 21
#define GPIO_MATRIX_ROW3 22
#define GPIO_MATRIX_COL0 2
#define GPIO_MATRIX_COL1 3
#define GPIO_MATRIX_COL2 4
#define GPIO_MATRIX_COL3 5

/* I2C pins for 1.3" SH1106 OLED (on module connector) */
#define GPIO_I2C_SDA 10
#define GPIO_I2C_SCL 11

/* System constants */
#define GUITARPICO_SAMPLERATE 25000u
#define POT_MAX_VALUE 16384u

#ifndef LED_PIN
#define LED_PIN 25
#endif /* LED_PIN */

#ifdef __cplusplus
extern "C"
{
#endif

uint16_t read_potentiometer_value(uint v);

#define POTENTIOMETER_VALUE_SENSITIVITY 20
#define POTENTIOMETER_MAX 6

#ifdef __cplusplus
}
#endif


#endif /* _GUITARPICO_H */
