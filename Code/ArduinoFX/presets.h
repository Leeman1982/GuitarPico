#pragma once
#include "types.h"

void presetsInit();
void presetsLoadAll(SlotPreset slots[4]);
void presetSave(uint8_t slotIdx, const SlotPreset& p);
bool presetLoad(uint8_t slotIdx, SlotPreset& p);

// Global (not per-slot) settings — currently just the software input gain.
uint16_t presetsLoadGlobalGain(uint16_t dflt);
void     presetsSaveGlobalGain(uint16_t inGainQ8);
