#pragma once
#include <stdint.h>
#include "config.h"

// ── Effect type identifiers ───────────────────────────────────────────────────
enum EffectType : uint8_t {
    FX_NONE       = 0,
    FX_NOISEGATE,
    FX_COMPRESSOR,
    FX_OVERDRIVE,
    FX_DISTORTION,
    FX_CHORUS,
    FX_FLANGER,
    FX_PHASER,
    FX_TREMOLO,
    FX_DELAY,
    FX_REVERB,
    FX_COUNT
};

// ── One adjustable parameter (UI descriptor + live value) ─────────────────────
struct EffectParam {
    const char *name;
    int32_t     value;
    int32_t     minVal;
    int32_t     maxVal;
    int32_t     step;
    const char *unit;
};

// ── One effect slot in a preset chain ─────────────────────────────────────────
struct EffectConfig {
    EffectType type;
    int32_t    params[MAX_PARAMS];
};

// ── A complete 4-effect chain preset ─────────────────────────────────────────
struct SlotPreset {
    EffectConfig chain[CHAIN_LENGTH];
    char         name[12];
};

// ── Global application state (Core 0 only) ────────────────────────────────────
struct AppState {
    uint8_t    activeSlot;       // 0=FREE PLAY, 1=CLEAN, 2=RHYTHM, 3=LEAD
    bool       editMode;         // only valid when activeSlot == 0
    uint8_t    editEffectIdx;    // 0-3: which chain position
    uint8_t    editParamIdx;     // 0 = effect TYPE row, 1..N = parameter N
    SlotPreset slots[4];
    bool       displayDirty;
};

extern AppState g_app;

// Sentinel value for AppState::editEffectIdx: the global Input Gain row that
// sits before chain position 1 in edit mode.
#define EDIT_GLOBAL 0xFF

// ── Input peak level (written by Core 1, read by Core 0 for the meter) ───────
extern volatile int16_t g_inPeak;

// ── Software input gain, Q8 (256 = 1.0x). Written by Core 0, read by Core 1. ─
extern volatile uint16_t g_inGainQ8;

// ── Shared circular buffers (read and written only by Core 1) ─────────────────
// Core 0 never accesses these directly; volatile prevents compiler caching.
extern volatile int16_t  g_circBuf[CIRC_BUF_SIZE];
extern volatile int16_t  g_circBufClean[CIRC_BUF_SIZE];
extern volatile uint16_t g_circBufHead;
extern volatile uint16_t g_circBufCleanHead;

inline void circBufPush(int16_t s) {
    g_circBufHead = (g_circBufHead + 1) & (CIRC_BUF_SIZE - 1);
    g_circBuf[g_circBufHead] = s;
}
inline void circBufPushClean(int16_t s) {
    g_circBufCleanHead = (g_circBufCleanHead + 1) & (CIRC_BUF_SIZE - 1);
    g_circBufClean[g_circBufCleanHead] = s;
}
inline int16_t circBufRead(uint16_t age) {
    return g_circBuf[(uint16_t)(g_circBufHead - age) & (CIRC_BUF_SIZE - 1)];
}
inline int16_t circBufReadClean(uint16_t age) {
    return g_circBufClean[(uint16_t)(g_circBufCleanHead - age) & (CIRC_BUF_SIZE - 1)];
}
