#include "chain.h"
#include <string.h>

static const char* const kShortNames[FX_COUNT] = {
    "---", "NGT", "CMP", "OVD", "DST", "CHO", "FLG", "PHS", "TRM", "DLY", "RVB"
};

static const char* const kLongNames[FX_COUNT] = {
    "None", "NoiseGate", "Compressor", "Overdrive", "Distortion",
    "Chorus", "Flanger", "Phaser", "Tremolo", "Delay", "Reverb"
};

EffectChain::EffectChain() {
    for (int i = 0; i < CHAIN_LENGTH; i++)
        _slots[i] = &_null[i];
}

void EffectChain::loadFromConfig(const EffectConfig cfg[CHAIN_LENGTH]) {
    // Guard: each non-None effect type may only appear once in the chain.
    // Two slots sharing the same C++ instance would share all DSP state.
    bool usedTypes[FX_COUNT] = {};
    for (int i = 0; i < CHAIN_LENGTH; i++) {
        EffectType t = cfg[i].type;
        if (t != FX_NONE && (t >= FX_COUNT || usedTypes[t])) {
            _slots[i] = &_null[i];  // fall back to bypass
        } else {
            if (t != FX_NONE) usedTypes[t] = true;
            _assignSlot(i, t, cfg[i].params);
        }
    }
}

void EffectChain::setType(uint8_t slot, EffectType t) {
    if (slot >= CHAIN_LENGTH) return;
    if (t >= FX_COUNT) t = FX_NONE;
    if (t != FX_NONE) {
        for (uint8_t s = 0; s < CHAIN_LENGTH; s++)
            if (s != slot && _slots[s]->type() == t) return;  // already in use
    }
    _assignSlot(slot, t, nullptr);  // fresh instance at reset() defaults
}

int16_t EffectChain::process(int16_t sample) {
    for (int i = 0; i < CHAIN_LENGTH; i++)
        sample = _slots[i]->process(sample);
    return sample;
}

EffectType EffectChain::getType(uint8_t slot) const {
    if (slot >= CHAIN_LENGTH) return FX_NONE;
    return _slots[slot]->type();
}

uint8_t EffectChain::getParamCount(uint8_t slot) const {
    if (slot >= CHAIN_LENGTH) return 0;
    return _slots[slot]->paramCount();
}

int32_t EffectChain::getParam(uint8_t slot, uint8_t param) const {
    if (slot >= CHAIN_LENGTH) return 0;
    return _slots[slot]->getParam(param);
}

void EffectChain::setParam(uint8_t slot, uint8_t param, int32_t value) {
    if (slot >= CHAIN_LENGTH) return;
    AudioEffect* fx = _slots[slot];
    if (param >= fx->paramCount()) return;
    if (value < fx->paramMin(param)) value = fx->paramMin(param);
    if (value > fx->paramMax(param)) value = fx->paramMax(param);
    fx->setParam(param, value);
}

const char* EffectChain::getParamName(uint8_t slot, uint8_t param) const {
    if (slot >= CHAIN_LENGTH) return "";
    return _slots[slot]->paramName(param);
}

int32_t EffectChain::getParamMin(uint8_t slot, uint8_t param) const {
    if (slot >= CHAIN_LENGTH) return 0;
    return _slots[slot]->paramMin(param);
}

int32_t EffectChain::getParamMax(uint8_t slot, uint8_t param) const {
    if (slot >= CHAIN_LENGTH) return 1;
    return _slots[slot]->paramMax(param);
}

int32_t EffectChain::getParamStep(uint8_t slot, uint8_t param) const {
    if (slot >= CHAIN_LENGTH) return 1;
    return _slots[slot]->paramStep(param);
}

const char* EffectChain::getParamUnit(uint8_t slot, uint8_t param) const {
    if (slot >= CHAIN_LENGTH) return "";
    return _slots[slot]->paramUnit(param);
}

const char* EffectChain::getEffectShortName(uint8_t slot) const {
    if (slot >= CHAIN_LENGTH) return "---";
    EffectType t = _slots[slot]->type();
    if (t >= FX_COUNT) return "---";
    return kShortNames[t];
}

const char* EffectChain::getEffectLongName(uint8_t slot) const {
    if (slot >= CHAIN_LENGTH) return "None";
    EffectType t = _slots[slot]->type();
    if (t >= FX_COUNT) return "None";
    return kLongNames[t];
}

uint8_t EffectChain::totalParamCount() const {
    uint8_t total = 0;
    for (int i = 0; i < CHAIN_LENGTH; i++)
        total += _slots[i]->paramCount();
    return total;
}

AudioEffect* EffectChain::_effectForType(EffectType t) {
    switch (t) {
        case FX_NOISEGATE:  return &_ng;
        case FX_COMPRESSOR: return &_comp;
        case FX_OVERDRIVE:  return &_ovd;
        case FX_DISTORTION: return &_dist;
        case FX_CHORUS:     return &_cho;
        case FX_FLANGER:    return &_fla;
        case FX_PHASER:     return &_pha;
        case FX_TREMOLO:    return &_trem;
        case FX_DELAY:      return &_dly;
        case FX_REVERB:     return &_rev;
        default:            return nullptr;
    }
}

void EffectChain::_assignSlot(uint8_t idx, EffectType t, const int32_t params[MAX_PARAMS]) {
    AudioEffect* fx = _effectForType(t);
    if (!fx) {
        _slots[idx] = &_null[idx];
        return;
    }
    fx->reset();
    if (params) {
        // Values coming from flash may be stale/corrupt — clamp to legal range
        for (uint8_t p = 0; p < fx->paramCount() && p < MAX_PARAMS; p++) {
            int32_t v = params[p];
            if (v < fx->paramMin(p)) v = fx->paramMin(p);
            if (v > fx->paramMax(p)) v = fx->paramMax(p);
            fx->setParam(p, v);
        }
    }
    _slots[idx] = fx;
}
