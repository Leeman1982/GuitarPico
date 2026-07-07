#pragma once
#include "types.h"
#include "chain.h"

void displayInit();
void displaySplash();
void displayUpdate(const AppState& s, EffectChain& chain);
void displayShowSaved(uint8_t targetSlot);  // brief "SAVED" confirmation
