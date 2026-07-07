/*
 * ArduinoFX v2 — Guitar Effects Processor
 *
 * Raspberry Pi Pico 2 (RP2350) | PCM1808 I2S ADC in | PCM5102A I2S DAC out
 * SH1106 1.3" OLED | 4 momentary buttons
 * (Also runs unchanged on a Pico 1 / RP2040.)
 *
 * Core 0 : setup()/loop()   — UI, buttons, display, presets
 * Core 1 : setup1()/loop1() — per-sample audio: I2S in → effect chain → I2S out
 *
 * Libraries required — ONLY these two, nothing else:
 *   - arduino-pico core by Earle Philhower, v4.0+ (Board Manager)
 *   - U8g2 by olikraus (Library Manager)
 * I2S and EEPROM come built into the arduino-pico core.
 *
 * Clocking (see config.h): sys = 192 MHz so the PCM1808 master clock
 * (SCKI, 6.4 MHz on GP9) and the I2S bit clocks all divide it exactly.
 * The PCM1808 DOES NOT PRODUCE AUDIO unless SCKI is wired to GP9.
 */

#include <Arduino.h>
#include <Wire.h>
#include <I2S.h>
#include <pico/mutex.h>
#include <hardware/pwm.h>
#include <hardware/clocks.h>
#include <string.h>
#include "config.h"
#include "types.h"
#include "chain.h"
#include "presets.h"
#include "buttons.h"
#include "display.h"

// ── Global state definitions ──────────────────────────────────────────────────
AppState    g_app;
EffectChain g_effectChain;

volatile int16_t  g_circBuf[CIRC_BUF_SIZE];
volatile int16_t  g_circBufClean[CIRC_BUF_SIZE];
volatile uint16_t g_circBufHead      = 0;
volatile uint16_t g_circBufCleanHead = 0;
volatile int16_t  g_inPeak           = 0;
volatile uint16_t g_inGainQ8         = IN_GAIN_DEFAULT;

Button btn[BTN_COUNT];

// ── I2S streams (built-in arduino-pico PIO I2S, both master) ─────────────────
static I2S i2s_in(INPUT);
static I2S i2s_out(OUTPUT);

// ── Core 1 / Core 0 synchronisation ──────────────────────────────────────────
static mutex_t g_chainMutex;
static volatile bool g_audioReady = false;

// ── PCM1808 master clock ──────────────────────────────────────────────────────
// Exact 6.4 MHz (256 × fs) square wave from a PWM slice. Because PWM and the
// I2S PIO both run from the same 192 MHz system clock with integer dividers,
// SCKI is perfectly synchronous with LRCK — required by the PCM1808.
static void startAdcMasterClock() {
    gpio_set_function(PIN_ADC_SCKI, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(PIN_ADC_SCKI);
    uint chan  = pwm_gpio_to_channel(PIN_ADC_SCKI);
    uint32_t div = clock_get_hz(clk_sys) / ADC_SCKI_HZ;   // 192 MHz / 6.4 MHz = 30
    pwm_set_clkdiv_int_frac(slice, 1, 0);
    pwm_set_wrap(slice, div - 1);
    pwm_set_chan_level(slice, chan, div / 2);             // 50% duty
    pwm_set_enabled(slice, true);
}

// ── Edit-mode navigation ──────────────────────────────────────────────────────
// Each chain position exposes a flat list of rows:
//   row 0     = effect TYPE (always present, so empty slots are editable too)
//   row 1..N  = the effect's parameters

static void navRows(int8_t delta) {
    // The global Input Gain row sits before chain position 1.
    if (g_app.editEffectIdx == EDIT_GLOBAL) {
        if (delta > 0) { g_app.editEffectIdx = 0; g_app.editParamIdx = 0; }
        return;  // delta < 0 stays put (top of the list)
    }

    int slot = g_app.editEffectIdx;
    int row  = g_app.editParamIdx;

    if (delta > 0) {
        if (row < (int)g_effectChain.getParamCount((uint8_t)slot)) {
            row++;
        } else if (slot + 1 < CHAIN_LENGTH) {
            slot++; row = 0;
        }
    } else {
        if (row > 0) {
            row--;
        } else if (slot > 0) {
            slot--;
            row = (int)g_effectChain.getParamCount((uint8_t)slot);
        } else {
            // At chain pos 1, type row → step up to the global Input Gain row
            g_app.editEffectIdx = EDIT_GLOBAL;
            g_app.editParamIdx  = 0;
            return;
        }
    }
    g_app.editEffectIdx = (uint8_t)slot;
    g_app.editParamIdx  = (uint8_t)row;
}

// Next selectable type in direction dir, skipping types already used in
// other slots (each effect type exists once — two slots can't share state).
static EffectType nextFreeType(uint8_t slot, int8_t dir) {
    int t = (int)g_effectChain.getType(slot);
    for (int k = 0; k < FX_COUNT; k++) {
        t += dir;
        if (t < 0)          t = FX_COUNT - 1;
        if (t >= FX_COUNT)  t = 0;
        if (t == FX_NONE) return FX_NONE;
        bool used = false;
        for (uint8_t s = 0; s < CHAIN_LENGTH; s++)
            if (s != slot && g_effectChain.getType(s) == (EffectType)t) used = true;
        if (!used) return (EffectType)t;
    }
    return g_effectChain.getType(slot);
}

static void adjustCurrent(int8_t dir) {
    uint8_t slot = g_app.editEffectIdx;
    uint8_t row  = g_app.editParamIdx;

    if (slot == EDIT_GLOBAL) {
        // Global Input Gain — applied on Core 1; single 16-bit store is atomic
        int32_t g = (int32_t)g_inGainQ8 + dir * IN_GAIN_STEP;
        if (g < IN_GAIN_MIN) g = IN_GAIN_MIN;
        if (g > IN_GAIN_MAX) g = IN_GAIN_MAX;
        g_inGainQ8 = (uint16_t)g;
        return;
    }

    if (row == 0) {
        // TYPE row: swap the effect in this chain position
        EffectType nt = nextFreeType(slot, dir);
        mutex_enter_blocking(&g_chainMutex);
        g_effectChain.setType(slot, nt);
        mutex_exit(&g_chainMutex);

        // Mirror type + fresh defaults into the slot-0 config so it
        // survives switching slots and is what gets saved
        g_app.slots[0].chain[slot].type = g_effectChain.getType(slot);
        for (uint8_t p = 0; p < MAX_PARAMS; p++)
            g_app.slots[0].chain[slot].params[p] = g_effectChain.getParam(slot, p);
        return;
    }

    uint8_t p = row - 1;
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

    g_app.slots[0].chain[slot].params[p] = val;
}

// ── Slot switching ────────────────────────────────────────────────────────────

static void switchSlot(uint8_t idx) {
    g_app.activeSlot    = idx;
    g_app.editMode      = false;
    g_app.editEffectIdx = 0;
    g_app.editParamIdx  = 0;

    mutex_enter_blocking(&g_chainMutex);
    g_effectChain.loadFromConfig(g_app.slots[idx].chain);
    mutex_exit(&g_chainMutex);

    g_app.displayDirty = true;
}

// ── Save current (slot 0) chain → player slot 1-3 ────────────────────────────

static void saveToSlot(uint8_t targetSlot) {
    // Snapshot live chain back into the slot-0 config
    for (uint8_t e = 0; e < CHAIN_LENGTH; e++) {
        g_app.slots[0].chain[e].type = g_effectChain.getType(e);
        for (uint8_t p = 0; p < MAX_PARAMS; p++)
            g_app.slots[0].chain[e].params[p] = g_effectChain.getParam(e, p);
    }
    g_app.slots[targetSlot] = g_app.slots[0];
    strncpy(g_app.slots[targetSlot].name,
            (targetSlot == 1) ? "CLEAN" : (targetSlot == 2) ? "RHYTHM" : "LEAD",
            sizeof(g_app.slots[targetSlot].name));
    g_app.slots[targetSlot].name[sizeof(g_app.slots[targetSlot].name) - 1] = '\0';

    // Flash write — Core 1 is halted for a few ms, brief audio dropout is normal
    presetSave(targetSlot, g_app.slots[targetSlot]);

    displayShowSaved(targetSlot);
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
        // BTN1 long press = enter edit mode (slot 0 only).
        // Land on the Input Gain row first — set your level before effects.
        if (g_app.activeSlot == 0 && btn[0].longPress()) {
            g_app.editEffectIdx = EDIT_GLOBAL;
            g_app.editParamIdx  = 0;
            g_app.editMode      = true;
            g_app.displayDirty  = true;
        }
    } else {
        // Edit mode
        if (btn[0].shortPress()) { navRows(-1);       g_app.displayDirty = true; }
        if (btn[1].shortPress()) { navRows(+1);       g_app.displayDirty = true; }
        if (btn[2].shortPress()) { adjustCurrent(+1); g_app.displayDirty = true; }
        if (btn[3].shortPress()) { adjustCurrent(-1); g_app.displayDirty = true; }

        // Long press BTN2/3/4 = save current chain into slot 1/2/3
        if (btn[1].longPress()) { saveToSlot(1); }
        if (btn[2].longPress()) { saveToSlot(2); }
        if (btn[3].longPress()) { saveToSlot(3); }

        // Long press BTN1 = exit edit mode (persist input gain if changed)
        if (btn[0].longPress()) {
            presetsSaveGlobalGain(g_inGainQ8);
            g_app.editMode     = false;
            g_app.displayDirty = true;
        }
    }
}

// ══════════════════════════════════════════════════════════════════════════════
//  Core 0 — setup / loop
// ══════════════════════════════════════════════════════════════════════════════

void setup() {
    // Must happen before any clock-derived peripheral setup (I2S, PWM, I2C).
    // USB runs from its own PLL and is unaffected.
    set_sys_clock_khz(SYS_CLOCK_KHZ, true);

    Serial.begin(115200);   // USB debug — does not block if no PC attached

    displayInit();
    displaySplash();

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
    g_inGainQ8 = presetsLoadGlobalGain(IN_GAIN_DEFAULT);

    // Effect chain from slot 0 (free play — clean passthrough by default,
    // so the very first bring-up test is simply "do I hear my guitar?")
    g_effectChain.loadFromConfig(g_app.slots[0].chain);

    // Clear delay-line buffers
    memset((void*)g_circBuf,      0, sizeof(g_circBuf));
    memset((void*)g_circBufClean, 0, sizeof(g_circBufClean));
    g_circBufHead      = 0;
    g_circBufCleanHead = 0;

    mutex_init(&g_chainMutex);

    // PCM1808 needs its 6.4 MHz system clock before I2S starts
    startAdcMasterClock();

    // ── I2S input (PCM1808, RP2350 is clock master) ──────────────────────────
    i2s_in.setBCLK(PIN_I2S_IN_BCK);        // LRCK is automatically BCK+1
    i2s_in.setDATA(PIN_I2S_IN_DATA);
    i2s_in.setBitsPerSample(32);
    i2s_in.setFrequency(SAMPLE_RATE);
    i2s_in.setBuffers(4, 32);              // 4 × 16 stereo frames ≈ 2.6 ms
    bool inOk = i2s_in.begin();

    // ── I2S output (PCM5102A, RP2350 is clock master) ────────────────────────
    i2s_out.setBCLK(PIN_I2S_OUT_BCK);      // LRCK is automatically BCK+1
    i2s_out.setDATA(PIN_I2S_OUT_DATA);
    i2s_out.setBitsPerSample(32);
    i2s_out.setFrequency(SAMPLE_RATE);
    i2s_out.setBuffers(4, 32);
    bool outOk = i2s_out.begin();

    Serial.printf("ArduinoFX v2  sys=%lu Hz  fs=%u Hz  I2S in:%s out:%s\r\n",
                  (unsigned long)clock_get_hz(clk_sys), (unsigned)SAMPLE_RATE,
                  inOk ? "OK" : "FAIL", outOk ? "OK" : "FAIL");

    delay(600);             // let the splash be seen
    g_audioReady = true;    // release Core 1
}

void loop() {
    handleButtons();

    // Animate the input level meter (~8 Hz) — shown on both the home and
    // edit screens, so refresh in either
    static uint32_t lastMeterMs = 0;
    if (millis() - lastMeterMs >= 120) {
        lastMeterMs = millis();
        g_app.displayDirty = true;
    }

    if (g_app.displayDirty) {
        displayUpdate(g_app, g_effectChain);
        g_app.displayDirty = false;
    }

    delay(5);
}

// ══════════════════════════════════════════════════════════════════════════════
//  Core 1 — audio (arduino-pico multicore: setup1/loop1)
// ══════════════════════════════════════════════════════════════════════════════

void setup1() {
    // Nothing — Core 1 waits for Core 0 to finish initialisation
}

void loop1() {
    if (!g_audioReady) return;

    int32_t l = 0, r = 0;
    if (!i2s_in.read32(&l, &r)) return;    // blocks until a stereo frame arrives

    // Sum L+R so the guitar works on either input channel of the PCM1808
    // module (a mono TS plug normally lands on LEFT; RIGHT then reads ~0),
    // then apply the software input gain in the FULL-resolution domain — i.e.
    // before the shift down to the 14-bit DSP range — so boosting a quiet
    // passive pickup costs essentially no noise. gain=256 (1.0x) reproduces
    // the plain `(l>>18)+(r>>18)` path exactly. int64 math prevents overflow.
    int64_t sum = (int64_t)l + (int64_t)r;
    int32_t s = (int32_t)((sum * (int32_t)g_inGainQ8) >> (I2S_IN_SHIFT + IN_GAIN_Q));

    // DC blocker (~2 Hz one-pole) — keeps ADC offset out of the gate,
    // distortion and compressor thresholds
    static int32_t dcAcc = 0;
    dcAcc += (((int32_t)(s << 12)) - dcAcc) >> 11;
    s -= (dcAcc >> 12);

    int16_t dry = (int16_t)clamp_prec(s);

    // Peak tracker for the UI level meter (Core 1 is the only writer)
    int16_t a = dry < 0 ? -dry : dry;
    if (a > g_inPeak) g_inPeak = a;
    else              g_inPeak -= (g_inPeak >> 11);

    mutex_enter_blocking(&g_chainMutex);
    circBufPushClean(dry);
    int16_t wet = g_effectChain.process(dry);
    circBufPush(wet);
    mutex_exit(&g_chainMutex);

    int32_t out = ((int32_t)wet) << I2S_OUT_SHIFT;
    i2s_out.write32(out, out);             // mono → both DAC channels
}
