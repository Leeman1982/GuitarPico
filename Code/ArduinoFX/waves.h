#pragma once
#include <stdint.h>
#include "config.h"

extern const int16_t table_sine[WAVETABLES_LENGTH];

inline int32_t sine_wave_table(uint32_t n) {
    return table_sine[n & (WAVETABLES_LENGTH - 1)];
}
