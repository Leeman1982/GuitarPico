#pragma once

// ── Sample rate ──────────────────────────────────────────────────────────────
#define SAMPLE_RATE        25000u
#define AUDIO_BLOCK_SIZE   64        // samples per I2S block

// ── Circular buffer ───────────────────────────────────────────────────────────
#define CIRC_BUF_BITS      15
#define CIRC_BUF_SIZE      (1u << CIRC_BUF_BITS)   // 32768 samples ≈ 1.31 s

// ── Effect chain ─────────────────────────────────────────────────────────────
#define CHAIN_LENGTH       4
#define MAX_PARAMS         4
#define PHASER_STAGES      4        // reduced from original 8 to save RAM

// ── I2S – PCM1808 input (BCK on N, WS on N+1) ────────────────────────────────
#define PIN_I2S_IN_BCK     10
#define PIN_I2S_IN_WS      11
#define PIN_I2S_IN_DATA    12

// ── I2S – PCM5102A output ─────────────────────────────────────────────────────
#define PIN_I2S_OUT_BCK    26
#define PIN_I2S_OUT_WS     27
#define PIN_I2S_OUT_DATA   28

// ── OLED (SH1106, I2C0) ───────────────────────────────────────────────────────
#define PIN_SDA            4
#define PIN_SCL            5
#define OLED_I2C_ADDR      0x3C
#define OLED_I2C_HZ        400000

// ── Buttons (INPUT_PULLUP, active-low) ───────────────────────────────────────
#define PIN_BTN1           0
#define PIN_BTN2           1
#define PIN_BTN3           2
#define PIN_BTN4           3
#define BTN_COUNT          4

// ── DSP fixed-point constants (from original dsp.h) ──────────────────────────
#define QUANTIZATION_BITS  15
#define QUANTIZATION_MAX   (1 << QUANTIZATION_BITS)   // 32768
#define ADC_PREC_VALUE     16384
#define WAVETABLES_LENGTH  1024
#define MATH_PI_F          3.1415926535f
