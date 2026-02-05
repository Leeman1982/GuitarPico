// effect_chain.h - Zombi SS Effect Chain Manager
// Manages the serial chain of effects and dual-core audio processing

#ifndef ZOMBI_EFFECT_CHAIN_H
#define ZOMBI_EFFECT_CHAIN_H

#include "config.h"
#include "dsp_effects.h"

// ============================================================
// Preset Data Structure (stored in flash)
// ============================================================
struct EffectSlot {
    EffectType type;
    bool       enabled;
    int32_t    params[12];   // Max 12 params per effect
    uint8_t    paramCount;
};

struct Preset {
    uint32_t   magic;
    char       name[PRESET_NAME_LEN];
    EffectSlot slots[MAX_EFFECTS_CHAIN];
    uint8_t    slotCount;
    uint8_t    padding[3];
};

// ============================================================
// Effect Chain
// ============================================================
class EffectChain {
public:
    void init();
    void resetAll();

    // Process a single sample through the entire chain
    int16_t process(int16_t sample);

    // Chain management
    int  getSlotCount() const { return slotCount; }
    void setSlotCount(int n);

    EffectBase* getSlot(int idx);
    EffectType  getSlotType(int idx) const;
    bool        getSlotEnabled(int idx) const;
    void        setSlotEnabled(int idx, bool en);
    void        setSlotType(int idx, EffectType t);

    // Preset serialization
    void saveToPreset(Preset& p) const;
    void loadFromPreset(const Preset& p);
    void loadDefaults();

    // Bypass all effects
    bool bypassed = false;

private:
    EffectBase* slots[MAX_EFFECTS_CHAIN] = {};
    int slotCount = 4;  // Default: 4-slot chain
    void destroySlot(int idx);
};

extern EffectChain g_chain;

#endif // ZOMBI_EFFECT_CHAIN_H
