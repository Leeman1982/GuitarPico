// effect_chain.cpp - Zombi SS Effect Chain Manager

#include "effect_chain.h"
#include <cstring>

EffectChain g_chain;

void EffectChain::init() {
    for (int i = 0; i < MAX_EFFECTS_CHAIN; i++) {
        slots[i] = nullptr;
    }
    loadDefaults();
}

void EffectChain::resetAll() {
    for (int i = 0; i < MAX_EFFECTS_CHAIN; i++) {
        if (slots[i]) slots[i]->reset();
    }
}

int16_t EffectChain::process(int16_t sample) {
    if (bypassed) return sample;

    for (int i = 0; i < slotCount; i++) {
        if (slots[i] && slots[i]->enabled) {
            sample = slots[i]->process(sample);
        }
    }
    return sample;
}

void EffectChain::setSlotCount(int n) {
    if (n < 1) n = 1;
    if (n > MAX_EFFECTS_CHAIN) n = MAX_EFFECTS_CHAIN;
    // Destroy slots beyond new count
    for (int i = n; i < slotCount; i++) {
        destroySlot(i);
    }
    slotCount = n;
}

EffectBase* EffectChain::getSlot(int idx) {
    if (idx < 0 || idx >= MAX_EFFECTS_CHAIN) return nullptr;
    return slots[idx];
}

EffectType EffectChain::getSlotType(int idx) const {
    if (idx < 0 || idx >= MAX_EFFECTS_CHAIN || !slots[idx]) return FX_NONE;
    return slots[idx]->type;
}

bool EffectChain::getSlotEnabled(int idx) const {
    if (idx < 0 || idx >= MAX_EFFECTS_CHAIN || !slots[idx]) return false;
    return slots[idx]->enabled;
}

void EffectChain::setSlotEnabled(int idx, bool en) {
    if (idx >= 0 && idx < MAX_EFFECTS_CHAIN && slots[idx]) {
        slots[idx]->enabled = en;
    }
}

void EffectChain::setSlotType(int idx, EffectType t) {
    if (idx < 0 || idx >= MAX_EFFECTS_CHAIN) return;
    destroySlot(idx);
    slots[idx] = createEffect(t);
}

void EffectChain::destroySlot(int idx) {
    if (idx >= 0 && idx < MAX_EFFECTS_CHAIN && slots[idx]) {
        delete slots[idx];
        slots[idx] = nullptr;
    }
}

void EffectChain::saveToPreset(Preset& p) const {
    p.magic = FLASH_MAGIC;
    p.slotCount = slotCount;
    for (int i = 0; i < MAX_EFFECTS_CHAIN; i++) {
        if (i < slotCount && slots[i]) {
            p.slots[i].type = slots[i]->type;
            p.slots[i].enabled = slots[i]->enabled;
            p.slots[i].paramCount = slots[i]->getParamCount();
            for (int j = 0; j < p.slots[i].paramCount && j < 12; j++) {
                p.slots[i].params[j] = slots[i]->getParam(j);
            }
        } else {
            p.slots[i].type = FX_NONE;
            p.slots[i].enabled = false;
            p.slots[i].paramCount = 0;
        }
    }
}

void EffectChain::loadFromPreset(const Preset& p) {
    if (p.magic != FLASH_MAGIC) {
        loadDefaults();
        return;
    }
    slotCount = p.slotCount;
    if (slotCount < 1) slotCount = 1;
    if (slotCount > MAX_EFFECTS_CHAIN) slotCount = MAX_EFFECTS_CHAIN;

    for (int i = 0; i < MAX_EFFECTS_CHAIN; i++) {
        destroySlot(i);
        if (i < slotCount) {
            slots[i] = createEffect(p.slots[i].type);
            if (slots[i]) {
                slots[i]->enabled = p.slots[i].enabled;
                for (int j = 0; j < p.slots[i].paramCount && j < 12; j++) {
                    slots[i]->setParam(j, p.slots[i].params[j]);
                }
            }
        }
    }
}

void EffectChain::loadDefaults() {
    // Default chain: Distortion -> Chorus -> Delay -> Reverb
    for (int i = 0; i < MAX_EFFECTS_CHAIN; i++) destroySlot(i);
    slotCount = 4;

    slots[0] = createEffect(FX_DISTORTION);
    slots[0]->enabled = false;  // Start disabled

    slots[1] = createEffect(FX_CHORUS);
    slots[1]->enabled = false;

    slots[2] = createEffect(FX_DELAY);
    slots[2]->enabled = false;

    slots[3] = createEffect(FX_REVERB);
    slots[3]->enabled = false;
}
