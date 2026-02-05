// config.h - Zombi SS Guitar Multi-Effect Processor
// Hardware configuration for RP2350 + PCM5102 + SH1106 OLED + 4x4 Keypad

#ifndef ZOMBI_CONFIG_H
#define ZOMBI_CONFIG_H

// ============================================================
// Audio Configuration
// ============================================================
#define SAMPLE_RATE         44100
#define BITS_PER_SAMPLE     16
#define AUDIO_CHANNELS      1       // Mono processing, stereo output via I2S
#define SAMPLE_MAX          32767
#define SAMPLE_MIN          (-32768)

// Fixed-point math (Q15 format for 16-bit audio)
#define Q15_SHIFT           15
#define Q15_ONE             (1 << Q15_SHIFT)
#define Q15_HALF            (Q15_ONE >> 1)
#define MATH_PI_F           3.1415926535f

// ============================================================
// I2S DAC Output (PCM5102)
// ============================================================
#define I2S_OUT_BCK_PIN     16      // Bit Clock
#define I2S_OUT_WS_PIN      17      // Word Select (LRCK) - must be BCK+1 on RP2350
#define I2S_OUT_DATA_PIN    18      // Data Out to DAC

// ============================================================
// I2S ADC Input (PCM1808)
// ============================================================
#define I2S_IN_BCK_PIN      20      // Bit Clock
#define I2S_IN_WS_PIN       21      // Word Select (LRCK) - must be BCK+1 on RP2350
#define I2S_IN_DATA_PIN     22      // Data In from ADC

// PCM1808 configuration
// FMT pin: LOW = I2S format (24-bit, left-justified available via HIGH)
// MD0/MD1: Set sampling mode (slave mode recommended)
//   MD1=L MD0=L : Slave mode (MCU provides BCK + LRCK)
//   256fs, 384fs, 512fs master modes also available

// ============================================================
// I2C OLED Display (SH1106 1.3")
// ============================================================
#define OLED_SDA_PIN        4
#define OLED_SCL_PIN        5
#define OLED_I2C_ADDR       0x3C
#define OLED_WIDTH          128
#define OLED_HEIGHT         64
#define OLED_I2C_FREQ       400000  // 400kHz I2C

// ============================================================
// 4x4 Keypad Matrix
// ============================================================
#define KP_ROW1_PIN         6       // Row pins (active-low scan output)
#define KP_ROW2_PIN         7
#define KP_ROW3_PIN         8
#define KP_ROW4_PIN         9
#define KP_COL1_PIN         10      // Column pins (input with pullup)
#define KP_COL2_PIN         11
#define KP_COL3_PIN         12
#define KP_COL4_PIN         13

#define KP_ROWS             4
#define KP_COLS             4
#define KP_DEBOUNCE_MS      30

// Key mapping for guitar pedal UI
// Physical layout:
// [1] [2] [3] [A]
// [4] [5] [6] [B]
// [7] [8] [9] [C]
// [*] [0] [#] [D]
//
// Functional mapping:
// [FX1]   [FX2]   [FX3]   [UP]
// [FX4]   [FX5]   [FX6]   [DOWN]
// [SAVE]  [LOAD]  [TOGGL] [ENTER]
// [BACK]  [PREV]  [NEXT]  [MENU]

enum KeyFunction {
    KEY_FX1 = 0,  KEY_FX2,    KEY_FX3,    KEY_UP,
    KEY_FX4,      KEY_FX5,    KEY_FX6,    KEY_DOWN,
    KEY_SAVE,     KEY_LOAD,   KEY_TOGGLE, KEY_ENTER,
    KEY_BACK,     KEY_PREV,   KEY_NEXT,   KEY_MENU,
    KEY_NONE = 0xFF
};

// ============================================================
// Status LED
// ============================================================
#define LED_PIN             25

// ============================================================
// DSP Chain Configuration
// ============================================================
#define MAX_EFFECTS_CHAIN   8       // Max effects in chain
#define MAX_PRESETS         10      // Flash preset banks

// Circular buffer for delay-based effects (at 44.1kHz)
// 65536 samples = ~1.5 seconds of audio
#define CIRC_BUF_SIZE_BITS  16
#define CIRC_BUF_SIZE       (1u << CIRC_BUF_SIZE_BITS)
#define CIRC_BUF_MASK       (CIRC_BUF_SIZE - 1)

// ============================================================
// LFO / Wavetable
// ============================================================
#define WAVE_TABLE_SIZE     1024
#define WAVE_TABLE_MASK     (WAVE_TABLE_SIZE - 1)

// ============================================================
// Dual Core Assignment
// ============================================================
// Core 0: Audio processing (I2S in PCM1808, DSP chain, I2S out PCM5102)
// Core 1: UI processing (OLED, keypad, menu)

// ============================================================
// Flash Storage
// ============================================================
#define FLASH_PRESET_OFFSET (1024 * 1024)  // 1MB offset into flash
#define FLASH_MAGIC         0xD00DB055u
#define PRESET_NAME_LEN     16

#endif // ZOMBI_CONFIG_H
