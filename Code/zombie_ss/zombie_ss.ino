// zombie_ss.ino - Zombi SS Guitar Multi-Effect Processor
//
// Hardware: RP2350 (dual-core ARM Cortex-M33)
//           PCM5102 I2S DAC for audio output
//           ADC for guitar signal input
//           SH1106 1.3" OLED display (I2C)
//           4x4 matrix keypad
//
// Architecture:
//   Core 0: Audio processing (ADC -> DSP chain -> I2S DAC)
//   Core 1: UI processing (OLED display, keypad scanning, menu system)
//
// Inspired by GuitarPico (Daniel Marks) - algorithms ported to 44.1kHz/16-bit
// Uses Arduino Audio Tools for I2S output to PCM5102
//
// Branding: Zombi SS Guitar Multi-FX v1.0

#include <Arduino.h>
#include <I2S.h>
#include <Wire.h>
#include <pico/multicore.h>
#include <hardware/adc.h>
#include <hardware/dma.h>
#include <hardware/irq.h>

#include "config.h"
#include "dsp_effects.h"
#include "effect_chain.h"
#include "oled_ui.h"
#include "keypad.h"
#include "presets.h"

// ============================================================
// I2S Output (PCM5102 DAC)
// ============================================================
I2S i2sOut(OUTPUT);

// ============================================================
// Audio Processing State
// ============================================================
static volatile int16_t g_inputLevel = 0;   // For level meter display
static volatile int16_t g_outputLevel = 0;
static volatile uint32_t g_sampleCount = 0;

// DC offset removal (running average)
static int32_t g_dcAccum = 0;

// ============================================================
// Core 1 Entry: UI Processing
// ============================================================
void setup1() {
    // Core 1: Initialize UI components
    delay(100);  // Wait for Core 0 to set up shared resources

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
    Serial.println("RP2350 + PCM5102 DAC");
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

    // ---- ADC Setup ----
    adc_init();
    adc_gpio_init(ADC_INPUT_PIN);
    adc_select_input(0);  // ADC0 = GPIO26

    // ---- I2S Setup (PCM5102 DAC) ----
    i2sOut.setBCLK(I2S_BCK_PIN);        // Bit clock
    i2sOut.setDATA(I2S_DOUT_PIN);       // Data out
    i2sOut.setBitsPerSample(16);
    i2sOut.setBuffers(4, 256);           // 4 buffers of 256 samples
    if (!i2sOut.begin(SAMPLE_RATE)) {
        Serial.println("ERROR: I2S init failed!");
        while (1) {
            digitalWrite(LED_PIN, HIGH);
            delay(100);
            digitalWrite(LED_PIN, LOW);
            delay(100);
        }
    }

    Serial.println("Audio initialized.");
    Serial.print("Sample rate: ");
    Serial.println(SAMPLE_RATE);
    Serial.print("Effect chain slots: ");
    Serial.println(g_chain.getSlotCount());
    Serial.println("Ready.");
}

// ============================================================
// Core 0: Audio Processing Loop
// ============================================================
void loop() {
    // Read ADC (12-bit, 0-4095)
    uint16_t adcRaw = adc_read();

    // Convert to signed 16-bit: center at 0, scale to full range
    // ADC mid = ~2048, range 0-4095
    // Scale: (adcRaw - 2048) * 16 gives us roughly -32768 to +32767
    int32_t sample32 = ((int32_t)adcRaw - ADC_MID_VALUE) << 4;

    // DC offset removal (high-pass filter via running average)
    g_dcAccum = (g_dcAccum * 255) / 256 + sample32;
    sample32 -= g_dcAccum / 256;

    // Clip to int16_t range
    int16_t sample = clipSample(sample32);

    // Store clean sample in circular buffer (before effects)
    int16_t cleanSample = sample;

    // Process through effect chain
    sample = g_chain.process(sample);

    // Store both in circular buffer (for delay/reverb effects)
    circBufWrite(sample, cleanSample);

    // Update level meters (for UI display on Core 1)
    g_inputLevel = cleanSample;
    g_outputLevel = sample;
    g_sampleCount++;

    // Write stereo output to I2S (PCM5102 is stereo)
    // Duplicate mono to both channels
    int16_t stereoFrame[2] = { sample, sample };
    i2sOut.write((const uint8_t*)stereoFrame, 4);
}

// ============================================================
// Serial Command Interface (optional, runs on Core 0 idle time)
// ============================================================
void serialEvent() {
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '?') {
            // Print status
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
                    // Print params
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
            Serial.print("Samples processed: ");
            Serial.println(g_sampleCount);
        }
    }
}
