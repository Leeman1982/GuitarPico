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

// ── I2S – PCM1808 ADC input (BCK on N, WS on N+1 required by RP2040 PIO) ────
// PCM1808 hardware: MODE0=MODE1=GND (I2S slave), FMT=GND (I2S standard), VIN=3.3V
// IMPORTANT: PCM1808 also requires SCKI system clock (256/384/512 × fs).
//            At 25 kHz, SCKI = 6.4 MHz (256×fs). Wire SCKI to a spare GPIO
//            configured as PWM output at 6.4 MHz, or use an external oscillator.
#define PIN_I2S_IN_BCK     10
#define PIN_I2S_IN_WS      11
#define PIN_I2S_IN_DATA    12   // DOUT of PCM1808 → this GPIO

// ── I2S – PCM5102A DAC output ─────────────────────────────────────────────────
// PCM5102A hardware: FMT=GND (I2S standard), SCK=GND (internal PLL, no MCLK)
#define PIN_I2S_OUT_BCK    26
#define PIN_I2S_OUT_WS     27
#define PIN_I2S_OUT_DATA   28   // this GPIO → DIN of PCM5102A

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
// Audio sample range: -(ADC_PREC_VALUE/2) to (ADC_PREC_VALUE/2 - 1) = ±8192
#define ADC_PREC_VALUE     16384
#define WAVETABLES_LENGTH  1024
#define MATH_PI_F          3.1415926535f

// ── I2S bit-conversion constants ─────────────────────────────────────────────
// PCM1808 uses I2S standard (Philips) format: 32-bit frame, 24-bit audio.
//   bit 31    = 0 (one-BCK delay — always zero in I2S standard mode)
//   bit 30    = audio MSB (sign bit)
//   bits 29:7 = audio bits 22:0
//   bits 6:0  = zero padding
//
// Input  extraction: (int32_t)(word << 1) >> 18  → signed value in ±8192
//   (shifts sign bit from bit30 to bit31 before arithmetic right-shift)
// Output insertion:  ((uint32_t)((int32_t)wet << 17)) & 0x7FFFFFFF
//   (shifts audio MSB to bit30, forces bit31=0 for I2S standard delay)
