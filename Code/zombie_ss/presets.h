// presets.h - Zombi SS Flash Preset Storage
// Manages saving/loading effect chain presets to RP2350 flash

#ifndef ZOMBI_PRESETS_H
#define ZOMBI_PRESETS_H

#include <Arduino.h>
#include "config.h"
#include "effect_chain.h"

class PresetManager {
public:
    void init();

    // Save a preset to slot (0-based index)
    bool save(int slot, const Preset& p);

    // Load a preset from slot. Returns false if slot is empty/invalid.
    bool load(int slot, Preset& p);

    // Check if a slot has valid data
    bool isValid(int slot);

    // Erase a preset slot
    void erase(int slot);

    // Auto-save/load last used preset
    void saveLastUsed();
    void loadLastUsed();

private:
    // Calculate flash address for a given slot
    uint32_t slotAddress(int slot) const;
};

extern PresetManager g_presets;

#endif // ZOMBI_PRESETS_H
