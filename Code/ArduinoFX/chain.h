#pragma once
#include "types.h"
#include "effects.h"

class EffectChain {
public:
    EffectChain();

    // Swap in new config atomically (call with mutex held or before audio starts)
    void loadFromConfig(const EffectConfig cfg[CHAIN_LENGTH]);

    // Replace the effect in one slot with a fresh instance at its defaults.
    // Enforces the one-instance-per-type rule (call with mutex held).
    void setType(uint8_t slot, EffectType t);

    // Called per-sample by Core 1 audio task
    int16_t process(int16_t sample);

    // UI accessors — only safe to call from Core 0 while mutex held
    EffectType  getType(uint8_t slot) const;
    uint8_t     getParamCount(uint8_t slot) const;
    int32_t     getParam(uint8_t slot, uint8_t param) const;
    void        setParam(uint8_t slot, uint8_t param, int32_t value);
    const char* getParamName(uint8_t slot, uint8_t param) const;
    int32_t     getParamMin(uint8_t slot, uint8_t param) const;
    int32_t     getParamMax(uint8_t slot, uint8_t param) const;
    int32_t     getParamStep(uint8_t slot, uint8_t param) const;
    const char* getParamUnit(uint8_t slot, uint8_t param) const;
    const char* getEffectShortName(uint8_t slot) const;
    const char* getEffectLongName(uint8_t slot) const;
    uint8_t     totalParamCount() const;

private:
    // One static instance per effect type — no heap allocation
    NullEffect        _null[CHAIN_LENGTH];
    NoiseGateEffect   _ng;
    CompressorEffect  _comp;
    OverdriveEffect   _ovd;
    DistortionEffect  _dist;
    ChorusEffect      _cho;
    FlangerEffect     _fla;
    PhaserEffect      _pha;
    TremoloEffect     _trem;
    DelayEffect       _dly;
    ReverbEffect      _rev;

    AudioEffect* _slots[CHAIN_LENGTH];

    AudioEffect* _effectForType(EffectType t);
    // params may be nullptr → effect keeps its reset() defaults
    void         _assignSlot(uint8_t idx, EffectType t, const int32_t params[MAX_PARAMS]);
};

extern EffectChain g_effectChain;
