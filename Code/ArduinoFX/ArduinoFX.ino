/*
 * ArduinoFX — Guitar Effects Processor
 *
 * RP2040 | PCM1808 I2S ADC in | PCM5102A I2S DAC out
 * SH1106 1.3" OLED | 4 momentary buttons
 *
 * Core 0 : setup(), loop(), UI, presets
 * Core 1 : audio_task() — I2S read → effects chain → I2S write
 *
 * Libraries required:
 *   - arduino-pico (Earle Philhower) via Board Manager
 *   - arduino-audio-tools (pschatzmann) via Library Manager / ZIP
 *   - U8g2 (olikraus) via Library Manager
 */

#include <Arduino.h>
#include <Wire.h>
#include <pico/mutex.h>
#include "AudioTools.h"
#include "config.h"
#include "types.h"
#include "chain.h"
#include "presets.h"
#include "buttons.h"
#include "display.h"

// ── Global state definitions ──────────────────────────────────────────────────
AppState   g_app;
EffectChain g_effectChain;

volatile int16_t  g_circBuf[CIRC_BUF_SIZE];
volatile int16_t  g_circBufClean[CIRC_BUF_SIZE];
volatile uint16_t g_circBufHead      = 0;
volatile uint16_t g_circBufCleanHead = 0;

Button btn[BTN_COUNT];

// ── I2S streams ───────────────────────────────────────────────────────────────
static I2SStream i2s_in;
static I2SStream i2s_out;

// ── Core 1 / Core 0 synchronisation ──────────────────────────────────────────
static mutex_t g_chainMutex;

// ── Audio task (Core 1) ───────────────────────────────────────────────────────
void audio_task() {
    // Stereo I2S: each frame is L+R as two consecutive int32_t words.
    // AUDIO_BLOCK_SIZE is mono frame count; buffers hold 2× that.
    static int32_t inBuf[AUDIO_BLOCK_SIZE * 2];
    static int32_t outBuf[AUDIO_BLOCK_SIZE * 2];

    while (true) {
        int bytes = i2s_in.readBytes((uint8_t*)inBuf, sizeof(inBuf));
        if (bytes <= 0) continue;
        int n = bytes / 8;  // 8 bytes per stereo frame (2 × int32_t)

        mutex_enter_blocking(&g_chainMutex);

        for (int i = 0; i < n; i++) {
            // PCM1808 I2S standard format: bit31=0 (delay), bit30=audio MSB.
            // Shift sign from bit30 to bit31, arithmetic-right-shift to ±8192.
            int16_t dry = (int16_t)((int32_t)(inBuf[i * 2] << 1) >> 18);

            circBufPushClean(dry);
            int16_t wet = g_effectChain.process(dry);
            circBufPush(wet);

            // Place audio MSB at bit30; force bit31=0 (I2S standard delay bit).
            int32_t out32 = (int32_t)(((uint32_t)((int32_t)wet << 17)) & 0x7FFFFFFFu);
            outBuf[i * 2]     = out32;  // left
            outBuf[i * 2 + 1] = out32;  // right (mono → stereo)
        }

        mutex_exit(&g_chainMutex);

        i2s_out.writeBytes((uint8_t*)outBuf, (size_t)(n * 8));
    }
}

// ── Effect navigation helpers ─────────────────────────────────────────────────

static void globalParamNavigate(int8_t delta) {
    // Count total params across the chain; navigate as a flat list
    uint8_t slot = g_app.editEffectIdx;
    uint8_t p    = g_app.editParamIdx;

    if (delta > 0) {
        // advance
        if (p + 1 < g_effectChain.getParamCount(slot)) {
            g_app.editParamIdx++;
        } else {
            // move to next slot that has params
            for (uint8_t s2 = slot + 1; s2 < CHAIN_LENGTH; s2++) {
                if (g_effectChain.getParamCount(s2) > 0) {
                    g_app.editEffectIdx = s2;
                    g_app.editParamIdx  = 0;
                    break;
                }
            }
        }
    } else {
        // retreat
        if (p > 0) {
            g_app.editParamIdx--;
        } else {
            for (int8_t s2 = (int8_t)slot - 1; s2 >= 0; s2--) {
                if (g_effectChain.getParamCount(s2) > 0) {
                    g_app.editEffectIdx = (uint8_t)s2;
                    uint8_t pc = g_effectChain.getParamCount(s2);
                    g_app.editParamIdx  = pc > 0 ? pc - 1 : 0;
                    break;
                }
            }
        }
    }
}

static void adjustParam(int8_t dir) {
    uint8_t slot = g_app.editEffectIdx;
    uint8_t p    = g_app.editParamIdx;
    if (p >= g_effectChain.getParamCount(slot)) return;

    int32_t val  = g_effectChain.getParam(slot, p);
    int32_t step = g_effectChain.getParamStep(slot, p);
    int32_t minV = g_effectChain.getParamMin(slot, p);
    int32_t maxV = g_effectChain.getParamMax(slot, p);

    val += dir * step;
    if (val < minV) val = minV;
    if (val > maxV) val = maxV;

    mutex_enter_blocking(&g_chainMutex);
    g_effectChain.setParam(slot, p, val);
    mutex_exit(&g_chainMutex);

    // Mirror back into slot 0 preset so it survives chain reload
    g_app.slots[0].chain[slot].params[p] = val;
}

// ── Slot switching ────────────────────────────────────────────────────────────

static void switchSlot(uint8_t idx) {
    g_app.activeSlot = idx;
    g_app.editMode   = false;
    g_app.editEffectIdx = 0;
    g_app.editParamIdx  = 0;

    mutex_enter_blocking(&g_chainMutex);
    g_effectChain.loadFromConfig(g_app.slots[idx].chain);
    mutex_exit(&g_chainMutex);

    g_app.displayDirty = true;
}

// ── Save slot 0 → target ──────────────────────────────────────────────────────

static void saveToSlot(uint8_t targetSlot) {
    // Snapshot current live params back into slot 0 config
    for (uint8_t e = 0; e < CHAIN_LENGTH; e++) {
        g_app.slots[0].chain[e].type = g_effectChain.getType(e);
        for (uint8_t p = 0; p < MAX_PARAMS; p++)
            g_app.slots[0].chain[e].params[p] = g_effectChain.getParam(e, p);
    }
    g_app.slots[targetSlot] = g_app.slots[0];
    strncpy(g_app.slots[targetSlot].name,
            (targetSlot == 1) ? "CLEAN" : (targetSlot == 2) ? "RHYTHM" : "LEAD", 12);
    presetSave(targetSlot, g_app.slots[targetSlot]);

    displayShowSaved(targetSlot);  // brief confirmation overlay
    g_app.displayDirty = true;
}

// ── Button logic ──────────────────────────────────────────────────────────────

static void handleButtons() {
    for (int i = 0; i < BTN_COUNT; i++) btn[i].update();

    if (!g_app.editMode) {
        // Short press = slot select
        for (int i = 0; i < BTN_COUNT; i++) {
            if (btn[i].shortPress()) {
                switchSlot((uint8_t)i);
                return;
            }
        }
        // BTN1 long press = enter edit (slot 0 only)
        if (g_app.activeSlot == 0 && btn[0].longPress()) {
            // Pick first slot/param that has parameters
            g_app.editEffectIdx = 0;
            g_app.editParamIdx  = 0;
            for (uint8_t e = 0; e < CHAIN_LENGTH; e++) {
                if (g_effectChain.getParamCount(e) > 0) {
                    g_app.editEffectIdx = e;
                    break;
                }
            }
            g_app.editMode     = true;
            g_app.displayDirty = true;
        }
    } else {
        // Edit mode
        if (btn[0].shortPress()) { globalParamNavigate(-1); g_app.displayDirty = true; }
        if (btn[1].shortPress()) { globalParamNavigate(+1); g_app.displayDirty = true; }
        if (btn[2].shortPress()) { adjustParam(+1);         g_app.displayDirty = true; }
        if (btn[3].shortPress()) { adjustParam(-1);         g_app.displayDirty = true; }

        // Long press = save slot 0 → slot N
        if (btn[1].longPress()) { saveToSlot(1); }
        if (btn[2].longPress()) { saveToSlot(2); }
        if (btn[3].longPress()) { saveToSlot(3); }

        // BTN1 long press = exit edit mode
        if (btn[0].longPress()) {
            g_app.editMode     = false;
            g_app.displayDirty = true;
        }
    }
}

// ── setup() ──────────────────────────────────────────────────────────────────
void setup() {
    // Overclock to 200 MHz for DSP headroom
    set_sys_clock_khz(200000, true);

    // OLED (must come before u8g2.begin inside displayInit)
    displayInit();

    // Buttons
    for (int i = 0; i < BTN_COUNT; i++)
        btn[i].begin((uint8_t)(PIN_BTN1 + i));

    // Presets + initial state
    presetsInit();
    g_app.activeSlot    = 0;
    g_app.editMode      = false;
    g_app.editEffectIdx = 0;
    g_app.editParamIdx  = 0;
    g_app.displayDirty  = true;
    presetsLoadAll(g_app.slots);

    // Effect chain from slot 0 (free play — empty by default)
    g_effectChain.loadFromConfig(g_app.slots[0].chain);

    // Clear circular buffers
    memset((void*)g_circBuf,      0, sizeof(g_circBuf));
    memset((void*)g_circBufClean, 0, sizeof(g_circBufClean));
    g_circBufHead      = 0;
    g_circBufCleanHead = 0;

    // Mutex for Core 1 / Core 0 chain access
    mutex_init(&g_chainMutex);

    // ── I2S input (PCM1808) ──────────────────────────────────────────────────
    auto cfg_in = i2s_in.defaultConfig(RX_MODE);
    cfg_in.sample_rate     = SAMPLE_RATE;
    cfg_in.bits_per_sample = 32;
    cfg_in.channels        = 2;
    cfg_in.i2s_format      = I2S_STD_FORMAT;
    cfg_in.is_master       = true;   // RP2040 drives BCK/LRCK; PCM1808 is slave
    cfg_in.pin_bck         = PIN_I2S_IN_BCK;
    cfg_in.pin_ws          = PIN_I2S_IN_WS;
    cfg_in.pin_data        = PIN_I2S_IN_DATA;
    i2s_in.begin(cfg_in);

    // ── I2S output (PCM5102A) ────────────────────────────────────────────────
    auto cfg_out = i2s_out.defaultConfig(TX_MODE);
    cfg_out.sample_rate     = SAMPLE_RATE;
    cfg_out.bits_per_sample = 32;
    cfg_out.channels        = 2;
    cfg_out.i2s_format      = I2S_STD_FORMAT;
    cfg_out.is_master       = true;
    cfg_out.pin_bck         = PIN_I2S_OUT_BCK;
    cfg_out.pin_ws          = PIN_I2S_OUT_WS;
    cfg_out.pin_data        = PIN_I2S_OUT_DATA;
    i2s_out.begin(cfg_out);

    // Launch audio processing on Core 1
    rp2040.launchCore1(audio_task);
}

// ── loop() (Core 0) ──────────────────────────────────────────────────────────
void loop() {
    handleButtons();

    if (g_app.displayDirty) {
        displayUpdate(g_app, g_effectChain);
        g_app.displayDirty = false;
    }

    delay(10);   // ~100 Hz UI loop
}
