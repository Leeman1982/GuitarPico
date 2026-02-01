// zombie_ss.ino - Zombi SS Guitar Multi-Effect Processor
//
// Hardware: RP2350 (dual-core ARM Cortex-M33)
//           PCM1808 I2S ADC for guitar input  (24-bit)
//           PCM5102 I2S DAC for audio output   (24-bit)
//           SH1106 1.3" OLED display (I2C)
//           4x4 matrix keypad
//
// Architecture:
//   Core 0: Audio processing (PCM1808 I2S in -> DSP chain -> PCM5102 I2S out)
//   Core 1: UI processing (OLED display, keypad scanning, menu system)
//
// I2S is handled by the built-in arduino-pico I2S library (PIO-based).
// NO external audio libraries required - only Wire for I2C OLED.
//
// Inspired by GuitarPico (Daniel Marks) - algorithms ported to 44.1kHz/16-bit
// Branding: Zombi SS Guitar Multi-FX v1.0

#include <Arduino.h>
#include <I2S.h>
#include <Wire.h>
#include <pico/multicore.h>

#include "config.h"
#include "dsp_effects.h"
#include "effect_chain.h"
#include "oled_ui.h"
#include "keypad.h"
#include "presets.h"

// ============================================================
// I2S Instances
//   - i2sIn:  PCM1808 ADC (guitar signal input)
//   - i2sOut: PCM5102 DAC (processed audio output)
//
// arduino-pico I2S uses PIO state machines.
// RP2350 has PIO0 + PIO1, each with 4 SMs.
// Two independent I2S instances work fine.
//
// IMPORTANT: On RP2040/RP2350, WS pin is always BCK pin + 1.
// This is a PIO hardware constraint - you cannot freely assign WS.
// ============================================================
I2S i2sIn(INPUT);
I2S i2sOut(OUTPUT);

// ============================================================
// Audio Processing State
// ============================================================
volatile int16_t g_inputLevel = 0;    // For level meter display
volatile int16_t g_outputLevel = 0;
volatile uint32_t g_sampleCount = 0;

// DC offset removal (high-pass filter via running average)
static int32_t g_dcAccum = 0;

// ============================================================
// Core 1 Entry: UI Processing
// ============================================================
void setup1() {
    // Core 1: Initialize UI components
    delay(200);  // Let Core 0 finish shared resource init

    g_keypad.init();
    g_oled.init();

    // Show splash screen
    g_oled.drawSplash();
}

void loop1() {
    // Core 1: UI loop - runs independently from audio
    static uint32_t lastDisplay = 0;
    static uint32_t lastAutoSave = 0;
    uint32_t now = millis();

    // Scan keypad
    g_keypad.scan();

    // Check for key events
    KeyFunction key;
    if (g_keypad.keyPressed(key)) {
        g_oled.update(key);
    }

    // Update display at 30fps (splash auto-dismisses)
    if (now - lastDisplay >= 33) {
        lastDisplay = now;

        if (g_oled.getState() == MENU_SPLASH) {
            g_oled.update(KEY_NONE);  // Handle splash timeout
        }
        // Periodic redraw for level meter etc.
        if (g_oled.getState() == MENU_HOME) {
            g_oled.drawHome();
        }
    }

    // Auto-save last used preset every 30 seconds
    if (now - lastAutoSave >= 30000) {
        lastAutoSave = now;
        g_presets.saveLastUsed();
    }

    // LED heartbeat on Core 1
    static uint32_t lastBlink = 0;
    if (now - lastBlink >= 500) {
        lastBlink = now;
        static bool ledState = false;
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
    }
}

// ============================================================
// Core 0: Audio Setup
// ============================================================
void setup() {
    // Status LED
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, HIGH);

    // Serial for debug
    Serial.begin(115200);
    delay(500);
    Serial.println("Zombi SS Guitar Multi-FX v1.0");
    Serial.println("RP2350 // PCM1808 ADC + PCM5102 DAC");
    Serial.println("Initializing...");

    // Generate sine wavetable
    generateSineTable();

    // Initialize circular buffers
    memset(g_circBuf, 0, sizeof(g_circBuf));
    memset(g_circBufClean, 0, sizeof(g_circBufClean));
    g_circBufPos = 0;

    // Initialize effect chain
    g_chain.init();

    // Initialize preset manager and load last used
    g_presets.init();
    g_presets.loadLastUsed();

    // ---- I2S Input Setup (PCM1808 ADC) ----
    // PCM1808 wiring:
    //   BCK  -> GPIO 20
    //   LRCK -> GPIO 21  (auto: BCK+1)
    //   DOUT -> GPIO 22  (ADC data out = our data in)
    //   FMT  -> GND      (I2S standard format)
    //   MD0  -> GND  }
    //   MD1  -> GND  }   Slave mode: MCU provides BCK + LRCK
    //   SCKI -> tie to system clock or leave for slave mode
    //
    // PCM1808 is 24-bit but we read as 32-bit frames and truncate to 16-bit.
    // Reading as 16-bit also works (lower 8 bits of 24 are discarded by I2S).
    i2sIn.setBCLK(I2S_IN_BCK_PIN);
    i2sIn.setDATA(I2S_IN_DATA_PIN);
    i2sIn.setBitsPerSample(32);
    i2sIn.setBuffers(4, 256);
    if (!i2sIn.begin(SAMPLE_RATE)) {
        Serial.println("ERROR: I2S input (PCM1808) init failed!");
        while (1) {
            digitalWrite(LED_PIN, HIGH); delay(50);
            digitalWrite(LED_PIN, LOW);  delay(50);
        }
    }
    Serial.println("PCM1808 ADC initialized (I2S input).");

    // ---- I2S Output Setup (PCM5102 DAC) ----
    // PCM5102 wiring:
    //   BCK  -> GPIO 16
    //   LRCK -> GPIO 17  (auto: BCK+1)
    //   DIN  -> GPIO 18
    //   FMT  -> LOW (solder jumper) for I2S format
    //   XMT  -> HIGH (solder jumper) to enable output
    //   SCK  -> not connected (PCM5102 generates internally)
    i2sOut.setBCLK(I2S_OUT_BCK_PIN);
    i2sOut.setDATA(I2S_OUT_DATA_PIN);
    i2sOut.setBitsPerSample(16);
    i2sOut.setBuffers(4, 256);
    if (!i2sOut.begin(SAMPLE_RATE)) {
        Serial.println("ERROR: I2S output (PCM5102) init failed!");
        while (1) {
            digitalWrite(LED_PIN, HIGH); delay(100);
            digitalWrite(LED_PIN, LOW);  delay(100);
        }
    }
    Serial.println("PCM5102 DAC initialized (I2S output).");

    Serial.print("Sample rate: ");
    Serial.println(SAMPLE_RATE);
    Serial.print("Effect chain slots: ");
    Serial.println(g_chain.getSlotCount());
    Serial.println("Ready. Send '?' for status.");
}

// ============================================================
// Core 0: Audio Processing Loop
// ============================================================
void loop() {
    // ---- Read from PCM1808 via I2S ----
    // PCM1808 outputs 24-bit stereo I2S.
    // We read 32-bit frames (24-bit data left-aligned in 32-bit word).
    // Read left channel only (mono guitar input).
    int32_t left32 = 0, right32 = 0;

    // i2sIn.read() returns one sample at a time.
    // For stereo 32-bit: read two 32-bit values (L then R).
    left32 = i2sIn.read();
    right32 = i2sIn.read();  // Discard right channel

    // Convert 24-bit (in 32-bit container) to 16-bit signed.
    // PCM1808 data is MSB-aligned in 32-bit word:
    //   bits [31:8] = 24-bit audio, bits [7:0] = zero
    // Shift right by 16 to get the top 16 bits.
    int16_t rawSample = (int16_t)(left32 >> 16);

    // DC offset removal (high-pass filter)
    int32_t sample32 = (int32_t)rawSample;
    g_dcAccum = (g_dcAccum * 255) / 256 + sample32;
    sample32 -= g_dcAccum / 256;

    int16_t sample = clipSample(sample32);
    int16_t cleanSample = sample;

    // ---- Process through DSP effect chain ----
    sample = g_chain.process(sample);

    // ---- Write to circular buffer (for delay/reverb effects) ----
    circBufWrite(sample, cleanSample);

    // ---- Update level meters (read by Core 1 for UI) ----
    g_inputLevel = cleanSample;
    g_outputLevel = sample;
    g_sampleCount++;

    // ---- Write stereo output to PCM5102 via I2S ----
    // Duplicate mono to both L and R channels
    i2sOut.write(sample);   // Left
    i2sOut.write(sample);   // Right
}

// ============================================================
// Serial Command Interface (runs on Core 0 between audio frames)
// ============================================================
void serialEvent() {
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '?') {
            Serial.println("=== Zombi SS Status ===");
            Serial.print("Bypass: ");
            Serial.println(g_chain.bypassed ? "ON" : "OFF");
            Serial.print("Slots: ");
            Serial.println(g_chain.getSlotCount());
            for (int i = 0; i < g_chain.getSlotCount(); i++) {
                EffectBase* fx = g_chain.getSlot(i);
                Serial.print("  ");
                Serial.print(i + 1);
                Serial.print(": ");
                if (fx) {
                    Serial.print(effectName(fx->type));
                    Serial.print(fx->enabled ? " [ON]" : " [--]");
                    int pc = fx->getParamCount();
                    const ParamDef* defs = fx->getParamDefs();
                    if (defs) {
                        for (int j = 0; j < pc; j++) {
                            Serial.print("  ");
                            Serial.print(defs[j].name);
                            Serial.print("=");
                            Serial.print(fx->getParam(j));
                        }
                    }
                } else {
                    Serial.print("Empty");
                }
                Serial.println();
            }
            Serial.print("Samples: ");
            Serial.println(g_sampleCount);
        }
    }
}
