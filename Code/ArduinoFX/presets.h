#pragma once
#include "types.h"

void presetsInit();
void presetsLoadAll(SlotPreset slots[4]);
void presetSave(uint8_t slotIdx, const SlotPreset& p);
bool presetLoad(uint8_t slotIdx, SlotPreset& p);
