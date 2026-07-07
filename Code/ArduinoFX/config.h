#pragma once

// ═══════════════════════════════════════════════════════════════════════════
//  ArduinoFX v2 — configuration
//  Target: Raspberry Pi Pico 2 (RP2350). Also runs on Pico 1 (RP2040).
// ═══════════════════════════════════════════════════════════════════════════

// ── System clock ─────────────────────────────────────────────────────────────
// 192 MHz is chosen so that EVERY audio clock divides it exactly:
//   PCM1808 SCKI  = 256 × 25 kHz = 6.4  MHz = 192 MHz / 30   (integer)
//   I2S BCK       =  64 × 25 kHz = 1.6  MHz = 192 MHz / 120  (integer)
// Integer dividers mean zero clock jitter and SCKI stays perfectly
// synchronous with LRCK — a hard requirement of the PCM1808 in slave mode.
#define SYS_CLOCK_KHZ      192000u

// ── Sample rate ──────────────────────────────────────────────────────────────
// 25 kHz matches the original GuitarPico DSP tuning (LFO speeds, delay
// ranges, filter coefficients) and gives 12.5 kHz bandwidth — plenty for
// guitar. Do not change without re-checking the divider math above.
#define SAMPLE_RATE        25000u

// ── Circular buffer (shared delay line for delay/reverb/chorus/flanger) ─────
#define CIRC_BUF_BITS      15
#define CIRC_BUF_SIZE      (1u << CIRC_BUF_BITS)   // 32768 samples ≈ 1.31 s

// ── Effect chain ─────────────────────────────────────────────────────────────
#define CHAIN_LENGTH       4
#define MAX_PARAMS         4
#define PHASER_STAGES      4

// ── PCM1808 ADC master clock (SCKI) ──────────────────────────────────────────
// THE PCM1808 DOES NOT WORK WITHOUT THIS CLOCK. It is generated on-chip as
// a PWM square wave at exactly 256 × fs and must be wired to the module's
// SCK pin. See README wiring table.
#define PIN_ADC_SCKI       9
#define ADC_SCKI_HZ        (SAMPLE_RATE * 256u)    // 6.4 MHz

// ── I2S — PCM1808 ADC input ──────────────────────────────────────────────────
// RP2350 PIO I2S constraint: WS/LRCK pin MUST be BCK pin + 1.
// PCM1808 module setup: slave mode (MD0=MD1=LOW — default on common
// modules), FMT=LOW (I2S standard).
#define PIN_I2S_IN_BCK     10
#define PIN_I2S_IN_WS      11   // fixed at BCK+1 by hardware, listed for wiring
#define PIN_I2S_IN_DATA    12   // PCM1808 OUT/DOUT → this GPIO

// ── I2S — PCM5102A DAC output ────────────────────────────────────────────────
// PCM5102A module solder jumpers: FLT=L, DEMP=L, XSMT=H, FMT=L.
// Module SCK pin tied to GND (DAC uses its internal PLL from BCK).
#define PIN_I2S_OUT_BCK    26
#define PIN_I2S_OUT_WS     27   // fixed at BCK+1 by hardware, listed for wiring
#define PIN_I2S_OUT_DATA   28   // this GPIO → PCM5102A DIN

// ── I2S sample alignment ─────────────────────────────────────────────────────
// The built-in arduino-pico I2S library handles standard I2S (Philips)
// framing in its PIO program, so a read32() word already has the audio MSB
// at bit 31. DSP works in the GuitarPico ±8192 domain (14-bit), hence >>18.
#define I2S_IN_SHIFT       18
#define I2S_OUT_SHIFT      18

// ── OLED (SH1106 1.3", I2C0) ─────────────────────────────────────────────────
#define PIN_SDA            4
#define PIN_SCL            5
#define OLED_I2C_ADDR      0x3C
#define OLED_I2C_HZ        400000

// ── Buttons (INPUT_PULLUP, active-low, button between GPIO and GND) ─────────
#define PIN_BTN1           0
#define PIN_BTN2           1
#define PIN_BTN3           2
#define PIN_BTN4           3
#define BTN_COUNT          4

// ── DSP fixed-point constants (from original GuitarPico dsp.h) ───────────────
#define QUANTIZATION_BITS  15
#define QUANTIZATION_MAX   (1 << QUANTIZATION_BITS)   // 32768
// Audio sample range: -(ADC_PREC_VALUE/2) to (ADC_PREC_VALUE/2 - 1) = ±8192
#define ADC_PREC_VALUE     16384
#define WAVETABLES_LENGTH  1024
#define MATH_PI_F          3.1415926535f

// ── Input gain (software, applied in the 24-bit domain before truncation) ───
// Lets one buffer serve both pickup types: leave at 1.0x for hot active
// pickups, raise it for quiet passive pickups. Because the boost happens on
// the full-resolution ADC word BEFORE it is cut to the 14-bit DSP range,
// there is essentially no added noise. Set it with the on-screen IN meter.
#define IN_GAIN_Q          8
#define IN_GAIN_ONE        (1 << IN_GAIN_Q)      // 256 = 1.00x
#define IN_GAIN_MIN        IN_GAIN_ONE           // 1.00x
#define IN_GAIN_MAX        (16 * IN_GAIN_ONE)    // 16.0x
#define IN_GAIN_STEP       (IN_GAIN_ONE / 4)     // 0.25x per step
#define IN_GAIN_DEFAULT    IN_GAIN_ONE           // 1.00x on first boot

// ── Compile-time sanity checks for the clock plan ────────────────────────────
static_assert((SYS_CLOCK_KHZ * 1000u) % ADC_SCKI_HZ == 0,
              "SCKI must divide the system clock exactly");
static_assert((SYS_CLOCK_KHZ * 1000u) % (SAMPLE_RATE * 64u * 2u) == 0,
              "I2S bit clock must divide the system clock exactly");
