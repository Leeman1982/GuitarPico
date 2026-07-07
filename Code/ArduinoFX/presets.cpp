// Preset persistence — arduino-pico built-in EEPROM library.
//
// EEPROM on the Pico emulates a 4 KB region in the last flash sector and
// needs NO filesystem partition (works with the default "Flash Size" IDE
// setting). One blob holds player slots 1-3, protected by magic number,
// version and checksum — corrupt or first-boot flash falls back to the
// factory presets.
//
// EEPROM.commit() briefly halts Core 1 while flash is written, so expect a
// short audio dropout when saving a preset. Saving is user-initiated only.

#include "presets.h"
#include <EEPROM.h>
#include <string.h>
#include <stddef.h>

#define PRESET_MAGIC   0x47465832u   // "GFX2"
#define PRESET_VERSION 3

struct PresetBlob {
    uint32_t   magic;
    uint8_t    version;
    uint8_t    savedMask;    // bit n set → slot n+1 holds saved data
    uint16_t   inGainQ8;     // global software input gain (Q8, 256 = 1.0x)
    SlotPreset slots[3];     // player slots 1..3 (slot 0 is never persisted)
    uint16_t   checksum;
};

static PresetBlob s_blob;

static void blobCommit();   // forward declaration

static uint16_t blobChecksum(const PresetBlob& b) {
    const uint8_t* p = (const uint8_t*)&b;
    size_t n = offsetof(PresetBlob, checksum);
    uint16_t sum = 0xA5A5;
    for (size_t i = 0; i < n; i++)
        sum = (uint16_t)(sum * 31u + p[i]);
    return sum;
}

void presetsInit() {
    EEPROM.begin(1024);
    EEPROM.get(0, s_blob);
    if (s_blob.magic != PRESET_MAGIC ||
        s_blob.version != PRESET_VERSION ||
        s_blob.checksum != blobChecksum(s_blob)) {
        // Fresh chip or corrupt data — start empty, factory defaults apply
        memset(&s_blob, 0, sizeof(s_blob));
        s_blob.magic     = PRESET_MAGIC;
        s_blob.version   = PRESET_VERSION;
        s_blob.savedMask = 0;
        s_blob.inGainQ8  = IN_GAIN_DEFAULT;
    }
}

uint16_t presetsLoadGlobalGain(uint16_t dflt) {
    uint16_t g = s_blob.inGainQ8;
    if (g < IN_GAIN_MIN || g > IN_GAIN_MAX) return dflt;
    return g;
}

void presetsSaveGlobalGain(uint16_t inGainQ8) {
    if (inGainQ8 < IN_GAIN_MIN) inGainQ8 = IN_GAIN_MIN;
    if (inGainQ8 > IN_GAIN_MAX) inGainQ8 = IN_GAIN_MAX;
    if (s_blob.inGainQ8 == inGainQ8) return;   // avoid needless flash wear
    s_blob.inGainQ8 = inGainQ8;
    blobCommit();
}

static void blobCommit() {
    s_blob.checksum = blobChecksum(s_blob);
    EEPROM.put(0, s_blob);
    EEPROM.commit();
}

void presetSave(uint8_t slotIdx, const SlotPreset& p) {
    if (slotIdx < 1 || slotIdx > 3) return;
    s_blob.slots[slotIdx - 1] = p;
    s_blob.savedMask |= (uint8_t)(1u << (slotIdx - 1));
    blobCommit();
}

bool presetLoad(uint8_t slotIdx, SlotPreset& p) {
    if (slotIdx < 1 || slotIdx > 3) return false;
    if (!(s_blob.savedMask & (1u << (slotIdx - 1)))) return false;
    p = s_blob.slots[slotIdx - 1];
    // Belt-and-braces validation of data that came from flash
    for (int e = 0; e < CHAIN_LENGTH; e++)
        if (p.chain[e].type >= FX_COUNT) p.chain[e].type = FX_NONE;
    p.name[sizeof(p.name) - 1] = '\0';
    return true;
}

// ── Factory default presets ───────────────────────────────────────────────────

static void defaultFreePlay(SlotPreset& s) {
    strncpy(s.name, "FREE PLAY", sizeof(s.name));
    s.name[sizeof(s.name) - 1] = '\0';
    for (int i = 0; i < CHAIN_LENGTH; i++) {
        s.chain[i].type = FX_NONE;
        for (int p = 0; p < MAX_PARAMS; p++) s.chain[i].params[p] = 0;
    }
}

static void defaultClean(SlotPreset& s) {
    defaultFreePlay(s);
    strncpy(s.name, "CLEAN", sizeof(s.name));
    // Compressor: attack=40, release=400, atkThr=200, rlsThr=3000
    s.chain[0].type = FX_COMPRESSOR;
    s.chain[0].params[0] = 40;
    s.chain[0].params[1] = 400;
    s.chain[0].params[2] = 200;
    s.chain[0].params[3] = 3000;
}

static void defaultRhythm(SlotPreset& s) {
    defaultFreePlay(s);
    strncpy(s.name, "RHYTHM", sizeof(s.name));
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
    defaultFreePlay(s);
    strncpy(s.name, "LEAD", sizeof(s.name));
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

    SlotPreset defaults[3];
    defaultClean(defaults[0]);
    defaultRhythm(defaults[1]);
    defaultLead(defaults[2]);

    for (uint8_t i = 1; i <= 3; i++) {
        if (!presetLoad(i, slots[i]))
            slots[i] = defaults[i - 1];   // factory default, persisted on first save
    }
}
