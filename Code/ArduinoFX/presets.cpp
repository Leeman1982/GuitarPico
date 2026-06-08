#include "presets.h"
#include <Preferences.h>
#include <string.h>
#include <stdio.h>

static Preferences prefs;

// Key format: s{slot}e{effect}t  = type
//             s{slot}e{effect}p{param} = param value
static void makeKey(char *buf, uint8_t slot, uint8_t effect, int8_t param) {
    if (param < 0)
        snprintf(buf, 16, "s%de%dt", slot, effect);
    else
        snprintf(buf, 16, "s%de%dp%d", slot, effect, param);
}

void presetsInit() {
    prefs.begin("gfx", false);
}

void presetSave(uint8_t slotIdx, const SlotPreset& p) {
    char key[16];
    for (uint8_t e = 0; e < CHAIN_LENGTH; e++) {
        makeKey(key, slotIdx, e, -1);
        prefs.putInt(key, (int32_t)p.chain[e].type);
        for (uint8_t pp = 0; pp < MAX_PARAMS; pp++) {
            makeKey(key, slotIdx, e, pp);
            prefs.putInt(key, p.chain[e].params[pp]);
        }
    }
}

bool presetLoad(uint8_t slotIdx, SlotPreset& p) {
    char key[16];
    bool found = false;
    for (uint8_t e = 0; e < CHAIN_LENGTH; e++) {
        makeKey(key, slotIdx, e, -1);
        int32_t t = prefs.getInt(key, -1);
        if (t < 0 || t >= FX_COUNT) {
            p.chain[e].type = FX_NONE;
            for (uint8_t pp = 0; pp < MAX_PARAMS; pp++) p.chain[e].params[pp] = 0;
        } else {
            p.chain[e].type = (EffectType)t;
            found = true;
            for (uint8_t pp = 0; pp < MAX_PARAMS; pp++) {
                makeKey(key, slotIdx, e, pp);
                p.chain[e].params[pp] = prefs.getInt(key, 0);
            }
        }
    }
    return found;
}

// ── Hard-coded default presets ────────────────────────────────────────────────

static void defaultFreePlay(SlotPreset& s) {
    strncpy(s.name, "FREE PLAY", 12);
    for (int i = 0; i < CHAIN_LENGTH; i++) {
        s.chain[i].type = FX_NONE;
        for (int p = 0; p < MAX_PARAMS; p++) s.chain[i].params[p] = 0;
    }
}

static void defaultClean(SlotPreset& s) {
    strncpy(s.name, "CLEAN", 12);
    for (int i = 0; i < CHAIN_LENGTH; i++) {
        s.chain[i].type = FX_NONE;
        for (int p = 0; p < MAX_PARAMS; p++) s.chain[i].params[p] = 0;
    }
    // Compressor: attack=40, release=400, atkThr=200, rlsThr=3000
    s.chain[0].type = FX_COMPRESSOR;
    s.chain[0].params[0] = 40;
    s.chain[0].params[1] = 400;
    s.chain[0].params[2] = 200;
    s.chain[0].params[3] = 3000;
}

static void defaultRhythm(SlotPreset& s) {
    strncpy(s.name, "RHYTHM", 12);
    for (int i = 0; i < CHAIN_LENGTH; i++) {
        s.chain[i].type = FX_NONE;
        for (int p = 0; p < MAX_PARAMS; p++) s.chain[i].params[p] = 0;
    }
    // NoiseGate: threshold=150, response=3
    s.chain[0].type = FX_NOISEGATE;
    s.chain[0].params[0] = 150;
    s.chain[0].params[1] = 3;
    // Overdrive: threshold=80, amplitude=180
    s.chain[1].type = FX_OVERDRIVE;
    s.chain[1].params[0] = 80;
    s.chain[1].params[1] = 180;
}

static void defaultLead(SlotPreset& s) {
    strncpy(s.name, "LEAD", 12);
    for (int i = 0; i < CHAIN_LENGTH; i++) {
        s.chain[i].type = FX_NONE;
        for (int p = 0; p < MAX_PARAMS; p++) s.chain[i].params[p] = 0;
    }
    // NoiseGate: threshold=200, response=3
    s.chain[0].type = FX_NOISEGATE;
    s.chain[0].params[0] = 200;
    s.chain[0].params[1] = 3;
    // Distortion: gain=180, noiseGate=30, offset=0
    s.chain[1].type = FX_DISTORTION;
    s.chain[1].params[0] = 180;
    s.chain[1].params[1] = 30;
    s.chain[1].params[2] = 0;
    // Delay: delay_ms=320, feedback=100, mix=80
    s.chain[2].type = FX_DELAY;
    s.chain[2].params[0] = 320;
    s.chain[2].params[1] = 100;
    s.chain[2].params[2] = 80;
    // Reverb: roomSize=60, damping=150, mix=60
    s.chain[3].type = FX_REVERB;
    s.chain[3].params[0] = 60;
    s.chain[3].params[1] = 150;
    s.chain[3].params[2] = 60;
}

void presetsLoadAll(SlotPreset slots[4]) {
    // Slot 0 always starts as free play (not persisted)
    defaultFreePlay(slots[0]);

    // Factory defaults for slots 1-3 (used if flash has no saved data)
    SlotPreset defaults[3];
    defaultClean(defaults[0]);
    defaultRhythm(defaults[1]);
    defaultLead(defaults[2]);

    for (uint8_t i = 1; i <= 3; i++) {
        if (!presetLoad(i, slots[i])) {
            slots[i] = defaults[i - 1];
            presetSave(i, slots[i]);  // persist the factory default
        }
    }
}
