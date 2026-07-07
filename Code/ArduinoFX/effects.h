#pragma once
#include <stdint.h>
#include <math.h>
#include "config.h"
#include "types.h"
#include "waves.h"

// ── Fixed-point helpers (ported from original dsp.h) ─────────────────────────

inline float nyquist_fraction_omega(uint16_t frequency) {
    return ((float)frequency) * (2.0f * MATH_PI_F / (float)SAMPLE_RATE);
}
inline float float_a_value(float omega, uint16_t Q) {
    return sinf(omega) * 50.0f / (float)Q;
}
inline int32_t float_to_sampled_int(float x) {
    return (int32_t)(QUANTIZATION_MAX * x + 0.5f);
}
inline int16_t fractional_int_remove_offset(int32_t x) {
    return (int16_t)(x / QUANTIZATION_MAX);
}
inline int32_t clamp_prec(int32_t s) {
    if (s >  (ADC_PREC_VALUE / 2 - 1)) return  (ADC_PREC_VALUE / 2 - 1);
    if (s < -(ADC_PREC_VALUE / 2))     return -(ADC_PREC_VALUE / 2);
    return s;
}

// ── Sine counter index helper ─────────────────────────────────────────────────
// Converts a running 32-bit counter to a 0–1023 wavetable index.
// Slow LFO counters use the upper bits; fast use the lower 16.
inline uint32_t sine_idx_fast(uint32_t counter) {
    return (counter & 0xFFFFu) / (65536u / WAVETABLES_LENGTH);
}
inline uint32_t sine_idx_slow(uint32_t counter) {
    return (counter & 0xFFFF00u) / (0xFFFF0u / WAVETABLES_LENGTH);
}

// ── Abstract base class ───────────────────────────────────────────────────────
class AudioEffect {
public:
    virtual void        reset()                              = 0;
    virtual void        setParam(uint8_t idx, int32_t v)    = 0;
    virtual int32_t     getParam(uint8_t idx) const          = 0;
    virtual uint8_t     paramCount() const                   = 0;
    virtual const char* paramName(uint8_t idx) const         = 0;
    virtual int32_t     paramMin(uint8_t idx) const          = 0;
    virtual int32_t     paramMax(uint8_t idx) const          = 0;
    virtual int32_t     paramStep(uint8_t idx) const         = 0;
    virtual const char* paramUnit(uint8_t idx) const         = 0;
    virtual int16_t     process(int16_t sample)              = 0;
    virtual EffectType  type() const                         = 0;
    virtual ~AudioEffect() {}
};

// ── Null (bypass) ─────────────────────────────────────────────────────────────
class NullEffect : public AudioEffect {
public:
    void        reset() override {}
    void        setParam(uint8_t, int32_t) override {}
    int32_t     getParam(uint8_t) const override { return 0; }
    uint8_t     paramCount() const override { return 0; }
    const char* paramName(uint8_t) const override { return ""; }
    int32_t     paramMin(uint8_t) const override { return 0; }
    int32_t     paramMax(uint8_t) const override { return 0; }
    int32_t     paramStep(uint8_t) const override { return 1; }
    const char* paramUnit(uint8_t) const override { return ""; }
    int16_t     process(int16_t s) override { return s; }
    EffectType  type() const override { return FX_NONE; }
};

// ── Noise Gate ────────────────────────────────────────────────────────────────
class NoiseGateEffect : public AudioEffect {
public:
    // params: [0]=threshold (1-8192), [1]=response (1-3)
    void reset() override {
        _threshold = 30; _response = 3; _envelope = 0;
    }
    void setParam(uint8_t idx, int32_t v) override {
        if (idx == 0) _threshold = v;
        else if (idx == 1) _response = v;
    }
    int32_t getParam(uint8_t idx) const override {
        return idx == 0 ? _threshold : _response;
    }
    uint8_t     paramCount() const override { return 2; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Threshold","Response"};
        return n[i < 2 ? i : 0];
    }
    int32_t paramMin(uint8_t i)  const override { return i==0 ? 1 : 1; }
    int32_t paramMax(uint8_t i)  const override { return i==0 ? 8192 : 3; }
    int32_t paramStep(uint8_t i) const override { return i==0 ? 50 : 1; }
    const char* paramUnit(uint8_t) const override { return ""; }
    EffectType type() const override { return FX_NOISEGATE; }

    int16_t process(int16_t sample) override {
        uint32_t abss = sample < 0 ? -sample : sample;
        uint32_t env;
        switch (_response) {
            case 1: _envelope = (_envelope*127)/128 + abss; env = _envelope/128; break;
            case 2: _envelope = (_envelope*255)/256 + abss; env = _envelope/256; break;
            default:_envelope = (_envelope*511)/512 + abss; env = _envelope/512; break;
        }
        return (env > (uint32_t)_threshold) ? sample : 0;
    }
private:
    int32_t  _threshold, _response;
    uint32_t _envelope = 0;
};

// ── Compressor ────────────────────────────────────────────────────────────────
class CompressorEffect : public AudioEffect {
public:
    // params: [0]=attack (1-511), [1]=release (1-511),
    //         [2]=attack_threshold (0-16384), [3]=release_threshold (0-16384)
    void reset() override {
        _attack = 40; _release = 400;
        _atkThresh = 200; _rlsThresh = 3000;
        _gain = 4096; _level = 0; _skip = 0;
    }
    void setParam(uint8_t idx, int32_t v) override {
        switch(idx) {
            case 0: _attack    = v; break;
            case 1: _release   = v; break;
            case 2: _atkThresh = v; break;
            case 3: _rlsThresh = v; break;
        }
    }
    int32_t getParam(uint8_t idx) const override {
        switch(idx) {
            case 0: return _attack;
            case 1: return _release;
            case 2: return _atkThresh;
            case 3: return _rlsThresh;
        }
        return 0;
    }
    uint8_t     paramCount() const override { return 4; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Attack","Release","AtkThr","RlsThr"};
        return n[i < 4 ? i : 0];
    }
    int32_t paramMin(uint8_t i)  const override { return (i < 2) ? 1 : 0; }
    int32_t paramMax(uint8_t i)  const override { return (i < 2) ? 511 : 16384; }
    int32_t paramStep(uint8_t i) const override { return (i < 2) ? 10 : 200; }
    const char* paramUnit(uint8_t) const override { return ""; }
    EffectType type() const override { return FX_COMPRESSOR; }

    int16_t process(int16_t sample) override {
        int32_t s = ((int32_t)sample * _gain) / 4096;
        if (s >  (ADC_PREC_VALUE/2-1)) {
            s = ADC_PREC_VALUE/2-1;
            _gain = (_gain * (4096 - _release)) / 4096;
        } else if (s < -(ADC_PREC_VALUE/2)) {
            s = -ADC_PREC_VALUE/2;
            _gain = (_gain * (4096 - _release)) / 4096;
        }
        _level = (_level * 511) / 512 + (s < 0 ? -s : s);
        if (++_skip >= 4) {
            _skip = 0;
            int32_t nl = _level / 512;
            if (nl > _rlsThresh)
                _gain = (_gain * (4096 - _release)) / 4096;
            else if (nl < _atkThresh) {
                _gain = (_gain * (4096 + _attack)) / 4096;
                if (_gain > 16384) _gain = 16384;
            }
        }
        if (_gain < 4096) _gain = 4096;
        return (int16_t)s;
    }
private:
    int32_t _attack, _release, _atkThresh, _rlsThresh;
    int32_t _gain, _level, _skip;
};

// ── Overdrive ─────────────────────────────────────────────────────────────────
class OverdriveEffect : public AudioEffect {
public:
    // params: [0]=threshold (1-255), [1]=amplitude (1-255)
    void reset() override {
        _threshold = 64; _amplitude = 192;
        _recalc();
    }
    void setParam(uint8_t idx, int32_t v) override {
        if (idx == 0) _threshold = v;
        else if (idx == 1) _amplitude = v;
        _recalc();
    }
    int32_t getParam(uint8_t idx) const override {
        return idx == 0 ? _threshold : _amplitude;
    }
    uint8_t     paramCount() const override { return 2; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Threshold","Amplitude"};
        return n[i < 2 ? i : 0];
    }
    int32_t paramMin(uint8_t)  const override { return 1; }
    int32_t paramMax(uint8_t)  const override { return 255; }
    int32_t paramStep(uint8_t) const override { return 5; }
    const char* paramUnit(uint8_t) const override { return ""; }
    EffectType type() const override { return FX_OVERDRIVE; }

    int16_t process(int16_t sample) override {
        int32_t s = sample;
        int32_t abss = s < 0 ? -s : s;
        if (abss <= _x0) {
            abss = fractional_int_remove_offset(abss * _y0x0);
        } else {
            abss = fractional_int_remove_offset((abss - _x0) * _y01) + _y0;
        }
        if (abss > (ADC_PREC_VALUE/2-1)) abss = ADC_PREC_VALUE/2-1;
        return (int16_t)(s < 0 ? -abss : abss);
    }
private:
    int32_t _threshold, _amplitude;
    int32_t _x0, _y0, _y0x0, _y01;

    void _recalc() {
        _x0   = _threshold * (ADC_PREC_VALUE / 256);
        _y0   = _amplitude * (ADC_PREC_VALUE / 256);
        if (_x0 == 0) _x0 = 1;
        _y0x0 = _y0 * QUANTIZATION_MAX / _x0;
        int32_t denom = ADC_PREC_VALUE - _x0;
        if (denom == 0) denom = 1;
        _y01  = (ADC_PREC_VALUE - _y0) * QUANTIZATION_MAX / denom;
    }
};

// ── Distortion ────────────────────────────────────────────────────────────────
class DistortionEffect : public AudioEffect {
public:
    // params: [0]=gain (1-255), [1]=noise_gate (0-255), [2]=offset (0-255)
    void reset() override {
        _gain = 128; _noiseGate = 0; _offset = 0;
        _recalc();
    }
    void setParam(uint8_t idx, int32_t v) override {
        switch(idx) {
            case 0: _gain      = v; break;
            case 1: _noiseGate = v; _recalc(); break;
            case 2: _offset    = v; _recalc(); break;
        }
    }
    int32_t getParam(uint8_t idx) const override {
        switch(idx) { case 0: return _gain; case 1: return _noiseGate; case 2: return _offset; }
        return 0;
    }
    uint8_t     paramCount() const override { return 3; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Gain","NoiseGate","Offset"};
        return n[i < 3 ? i : 0];
    }
    int32_t paramMin(uint8_t i)  const override { return i==0 ? 1 : 0; }
    int32_t paramMax(uint8_t)    const override { return 255; }
    int32_t paramStep(uint8_t)   const override { return 5; }
    const char* paramUnit(uint8_t) const override { return ""; }
    EffectType type() const override { return FX_DISTORTION; }

    int16_t process(int16_t sample) override {
        int32_t s = sample;
        if (s > _lowThreshold && s < _highThreshold) s = 0;
        s = ((s + _offsetVal) * (_gain + 32)) / 32;
        return (int16_t)clamp_prec(s);
    }
private:
    int32_t _gain, _noiseGate, _offset;
    int32_t _lowThreshold, _highThreshold, _offsetVal;

    void _recalc() {
        _lowThreshold  = -_noiseGate * (ADC_PREC_VALUE / 256);
        _highThreshold =  _noiseGate * (ADC_PREC_VALUE / 256);
        _offsetVal     =  _offset    * (ADC_PREC_VALUE / 256);
    }
};

// ── Chorus ────────────────────────────────────────────────────────────────────
class ChorusEffect : public AudioEffect {
public:
    // params: [0]=speed (1-255), [1]=modulation (0-255),
    //         [2]=delay_samples (1-500), [3]=mix (0-255)
    void reset() override {
        _speed = 70; _mod = 128; _delaySamples = 32; _mix = 200;
        _sineCounter = 0; _sineCounterInc = _speed;
    }
    void setParam(uint8_t idx, int32_t v) override {
        switch(idx) {
            case 0: _speed = v; _sineCounterInc = v; break;
            case 1: _mod   = v; break;
            case 2: _delaySamples = v; break;
            case 3: _mix   = v; break;
        }
    }
    int32_t getParam(uint8_t idx) const override {
        switch(idx) { case 0: return _speed; case 1: return _mod;
                      case 2: return _delaySamples; case 3: return _mix; }
        return 0;
    }
    uint8_t     paramCount() const override { return 4; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Speed","Modulation","Depth","Mix"};
        return n[i < 4 ? i : 0];
    }
    int32_t paramMin(uint8_t i)  const override { return i==0?1 : i==2?1 : 0; }
    int32_t paramMax(uint8_t i)  const override { return i==0?255 : i==2?500 : 255; }
    int32_t paramStep(uint8_t i) const override { return i==2 ? 5 : 5; }
    const char* paramUnit(uint8_t) const override { return ""; }
    EffectType type() const override { return FX_CHORUS; }

    int16_t process(int16_t sample) override {
        _sineCounter += _sineCounterInc;
        int32_t sv   = sine_wave_table(sine_idx_slow(_sineCounter));
        int32_t modv = ((sv * _mod) + (int32_t)QUANTIZATION_MAX * 256) / 512;

        uint32_t ds   = ((uint32_t)_delaySamples * (uint32_t)modv);
        int32_t  frac = ds & (QUANTIZATION_MAX - 1);
        ds /= QUANTIZATION_MAX;

        int32_t ns = ((int32_t)circBufReadClean((uint16_t)ds) * (QUANTIZATION_MAX-1-frac)
                    + (int32_t)circBufReadClean((uint16_t)(ds+1)) * frac) / QUANTIZATION_MAX;

        return (int16_t)((ns * _mix + (int32_t)sample * (255 - _mix)) / 256);
    }
private:
    int32_t _speed, _mod, _delaySamples, _mix;
    uint32_t _sineCounter, _sineCounterInc;
};

// ── Flanger ───────────────────────────────────────────────────────────────────
class FlangerEffect : public AudioEffect {
public:
    // params: [0]=speed (1-255), [1]=modulation (0-255),
    //         [2]=delay_samples (1-200), [3]=feedback (0-255)
    void reset() override {
        _speed = 32; _mod = 255; _delaySamples = 70; _feedback = 128;
        _sineCounter = 0; _sineCounterInc = _speed;
    }
    void setParam(uint8_t idx, int32_t v) override {
        switch(idx) {
            case 0: _speed = v; _sineCounterInc = v; break;
            case 1: _mod   = v; break;
            case 2: _delaySamples = v; break;
            case 3: _feedback = v; break;
        }
    }
    int32_t getParam(uint8_t idx) const override {
        switch(idx) { case 0: return _speed; case 1: return _mod;
                      case 2: return _delaySamples; case 3: return _feedback; }
        return 0;
    }
    uint8_t     paramCount() const override { return 4; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Speed","Modulation","Depth","Feedback"};
        return n[i < 4 ? i : 0];
    }
    int32_t paramMin(uint8_t i)  const override { return i==0?1 : i==2?1 : 0; }
    int32_t paramMax(uint8_t i)  const override { return i==0?255 : i==2?200 : 255; }
    int32_t paramStep(uint8_t)   const override { return 5; }
    const char* paramUnit(uint8_t) const override { return ""; }
    EffectType type() const override { return FX_FLANGER; }

    int16_t process(int16_t sample) override {
        _sineCounter += _sineCounterInc;
        int32_t sv   = sine_wave_table(sine_idx_slow(_sineCounter));
        int32_t modv = ((sv * _mod) + (int32_t)QUANTIZATION_MAX * 256) / 512;
        uint32_t ds  = ((uint32_t)_delaySamples * (uint32_t)modv) / QUANTIZATION_MAX;
        int32_t s    = ((int32_t)circBufRead((uint16_t)ds) * _feedback
                      + (int32_t)sample * (255 - _feedback)) / 256;
        return (int16_t)s;
    }
private:
    int32_t _speed, _mod, _delaySamples, _feedback;
    uint32_t _sineCounter, _sineCounterInc;
};

// ── Phaser ────────────────────────────────────────────────────────────────────
class PhaserEffect : public AudioEffect {
public:
    // params: [0]=freq1 (100-2000 Hz), [1]=freq2 (100-2000 Hz),
    //         [2]=speed (1-255), [3]=mix (0-255)
    void reset() override {
        _freq1 = 300; _freq2 = 600; _speed = 60; _mix = 128;
        _sineCounter = 0;
        _sineCounterInc = _speed / 2;
        for (int i = 0; i < PHASER_STAGES; i++)
            _sd1[i] = _sd2[i] = _fd1[i] = _fd2[i] = 0;
        _recalcCoeff();
    }
    void setParam(uint8_t idx, int32_t v) override {
        switch(idx) {
            case 0: _freq1 = v; _recalcCoeff(); break;
            case 1: _freq2 = v; _recalcCoeff(); break;
            case 2: _speed = v; _sineCounterInc = v/2; break;
            case 3: _mix   = v; break;
        }
    }
    int32_t getParam(uint8_t idx) const override {
        switch(idx) { case 0: return _freq1; case 1: return _freq2;
                      case 2: return _speed; case 3: return _mix; }
        return 0;
    }
    uint8_t     paramCount() const override { return 4; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Freq1","Freq2","Speed","Mix"};
        return n[i < 4 ? i : 0];
    }
    int32_t paramMin(uint8_t i)  const override { return (i<2)?100:i==2?1:0; }
    int32_t paramMax(uint8_t i)  const override { return (i<2)?2000:i==2?255:255; }
    int32_t paramStep(uint8_t i) const override { return (i<2)?50:5; }
    const char* paramUnit(uint8_t i) const override { return (i<2)?"Hz":""; }
    EffectType type() const override { return FX_PHASER; }

    int16_t process(int16_t sample) override {
        _sineCounter += _sineCounterInc;
        int32_t sv = QUANTIZATION_MAX - 1
                   - (int32_t)(sine_wave_table(sine_idx_slow(_sineCounter)) < 0
                       ? -sine_wave_table(sine_idx_slow(_sineCounter))
                       :  sine_wave_table(sine_idx_slow(_sineCounter)));
        int32_t fa1 = _fa1_i1 + ((_fa1_i2 - _fa1_i1) * sv) / QUANTIZATION_MAX;

        int32_t fo = sample;
        for (int st = 0; st < PHASER_STAGES; st++) {
            int32_t lfo = fo;
            fo = fractional_int_remove_offset(
                     (int32_t)_fa2 * (lfo - _fd2[st])
                   + (int32_t)fa1  * (_sd1[st] - _fd1[st]))
                 + fractional_int_remove_offset((int32_t)_sd2[st] * float_to_sampled_int(0.999f));
            _sd2[st] = _sd1[st]; _sd1[st] = (int16_t)lfo;
            _fd2[st] = _fd1[st]; _fd1[st] = (int16_t)fo;
        }
        return (int16_t)((fo * _mix + (int32_t)sample * (255 - _mix)) / 256);
    }
private:
    int32_t  _freq1, _freq2, _speed, _mix;
    uint32_t _sineCounter, _sineCounterInc;
    int32_t  _fa1_i1, _fa1_i2, _fa2;
    int16_t  _sd1[PHASER_STAGES], _sd2[PHASER_STAGES];
    int16_t  _fd1[PHASER_STAGES], _fd2[PHASER_STAGES];

    void _recalcCoeff() {
        float w1 = nyquist_fraction_omega((uint16_t)_freq1);
        float w2 = nyquist_fraction_omega((uint16_t)_freq2);
        if (w1 > w2) { float t = w1; w1 = w2; w2 = t; }
        float a     = float_a_value(w1, 200);
        float bfpa0 = 0.999f / (1.0f + a);
        _fa1_i1 = float_to_sampled_int(-2.0f * cosf(w1) * bfpa0);
        _fa1_i2 = float_to_sampled_int(-2.0f * cosf(w2) * bfpa0);
        _fa2    = float_to_sampled_int((1.0f - a) * bfpa0);
    }
};

// ── Tremolo ───────────────────────────────────────────────────────────────────
class TremoloEffect : public AudioEffect {
public:
    // params: [0]=frequency (1-32 Hz), [1]=modulation (0-255)
    void reset() override {
        _freq = 6; _mod = 128;
        _sineCounter = 0;
        _sineCounterInc = (_freq * 65536u) / SAMPLE_RATE;
    }
    void setParam(uint8_t idx, int32_t v) override {
        if (idx == 0) { _freq = v; _sineCounterInc = (_freq * 65536u) / SAMPLE_RATE; }
        else if (idx == 1) _mod = v;
    }
    int32_t getParam(uint8_t idx) const override { return idx==0 ? _freq : _mod; }
    uint8_t     paramCount() const override { return 2; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Frequency","Depth"};
        return n[i < 2 ? i : 0];
    }
    int32_t paramMin(uint8_t i)  const override { return i==0?1:0; }
    int32_t paramMax(uint8_t i)  const override { return i==0?32:255; }
    int32_t paramStep(uint8_t i) const override { return i==0?1:5; }
    const char* paramUnit(uint8_t i) const override { return i==0?"Hz":""; }
    EffectType type() const override { return FX_TREMOLO; }

    int16_t process(int16_t sample) override {
        _sineCounter += _sineCounterInc;
        int32_t sv   = sine_wave_table(sine_idx_fast(_sineCounter));
        int32_t modv = ((sv * _mod) + (int32_t)QUANTIZATION_MAX * 256) / 512;
        return (int16_t)((int32_t)sample * modv / QUANTIZATION_MAX);
    }
private:
    int32_t _freq, _mod;
    uint32_t _sineCounter, _sineCounterInc;
};

// ── Delay ─────────────────────────────────────────────────────────────────────
class DelayEffect : public AudioEffect {
public:
    // params: [0]=delay_ms (1-1310 ms), [1]=feedback (0-255), [2]=mix (0-255)
    void reset() override {
        _delayMs = 320; _feedback = 100; _mix = 80;
        _delaySamples = (_delayMs * SAMPLE_RATE) / 1000;
        if (_delaySamples >= CIRC_BUF_SIZE) _delaySamples = CIRC_BUF_SIZE - 1;
    }
    void setParam(uint8_t idx, int32_t v) override {
        switch(idx) {
            case 0: _delayMs = v;
                    _delaySamples = ((uint32_t)_delayMs * SAMPLE_RATE) / 1000;
                    if (_delaySamples >= CIRC_BUF_SIZE) _delaySamples = CIRC_BUF_SIZE - 1;
                    break;
            case 1: _feedback = v; break;
            case 2: _mix      = v; break;
        }
    }
    int32_t getParam(uint8_t idx) const override {
        switch(idx) { case 0: return _delayMs; case 1: return _feedback; case 2: return _mix; }
        return 0;
    }
    uint8_t     paramCount() const override { return 3; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"Delay","Feedback","Mix"};
        return n[i < 3 ? i : 0];
    }
    int32_t paramMin(uint8_t)    const override { return 1; }
    int32_t paramMax(uint8_t i)  const override { return i==0?1310:255; }
    int32_t paramStep(uint8_t i) const override { return i==0?10:5; }
    const char* paramUnit(uint8_t i) const override { return i==0?"ms":""; }
    EffectType type() const override { return FX_DELAY; }

    int16_t process(int16_t sample) override {
        int32_t delayed = circBufRead((uint16_t)_delaySamples);
        int32_t s = ((int32_t)sample + (delayed * _feedback) / 256) / 2;
        return (int16_t)clamp_prec((s * _mix + (int32_t)sample * (255 - _mix)) / 256);
    }
private:
    int32_t  _delayMs, _feedback, _mix;
    uint32_t _delaySamples;
};

// ── Reverb (3-tap room) ───────────────────────────────────────────────────────
class ReverbEffect : public AudioEffect {
public:
    // params: [0]=room_size (1-100), [1]=damping (0-255), [2]=mix (0-255)
    // room_size scales three tap delays; damping is a 1-pole LP on each tap.
    void reset() override {
        _roomSize = 60; _damping = 150; _mix = 60;
        _recalcTaps();
        for (int i=0;i<3;i++) _lpState[i] = 0;
    }
    void setParam(uint8_t idx, int32_t v) override {
        switch(idx) {
            case 0: _roomSize = v; _recalcTaps(); break;
            case 1: _damping  = v; break;
            case 2: _mix      = v; break;
        }
    }
    int32_t getParam(uint8_t idx) const override {
        switch(idx) { case 0: return _roomSize; case 1: return _damping; case 2: return _mix; }
        return 0;
    }
    uint8_t     paramCount() const override { return 3; }
    const char* paramName(uint8_t i) const override {
        static const char* n[] = {"RoomSize","Damping","Mix"};
        return n[i < 3 ? i : 0];
    }
    int32_t paramMin(uint8_t i)  const override { return i==0?1:0; }
    int32_t paramMax(uint8_t i)  const override { return i==0?100:255; }
    int32_t paramStep(uint8_t)   const override { return 5; }
    const char* paramUnit(uint8_t) const override { return ""; }
    EffectType type() const override { return FX_REVERB; }

    int16_t process(int16_t sample) override {
        int32_t s = (int32_t)sample * 256;
        for (int i = 0; i < 3; i++) {
            if (_amp[i] != 0) {
                int32_t tap = circBufReadClean((uint16_t)_taps[i]);
                // 1-pole LP damping
                _lpState[i] = (_lpState[i] * _damping + tap * (255 - _damping)) / 256;
                s += (int32_t)_lpState[i] * _amp[i];
            }
        }
        s /= (4 * 256);
        int32_t out = clamp_prec(s);
        return (int16_t)((out * _mix + (int32_t)sample * (255 - _mix)) / 256);
    }
private:
    int32_t  _roomSize, _damping, _mix;
    uint32_t _taps[3];
    int32_t  _amp[3];
    int32_t  _lpState[3];

    void _recalcTaps() {
        // Three taps at ~20 ms, ~35 ms, ~55 ms scaled by room_size
        uint32_t base = ((uint32_t)_roomSize * SAMPLE_RATE) / 2000;
        _taps[0] = base;
        _taps[1] = base * 17 / 10;
        _taps[2] = base * 27 / 10;
        for (int i=0;i<3;i++) {
            if (_taps[i] >= CIRC_BUF_SIZE) _taps[i] = CIRC_BUF_SIZE - 1;
            _amp[i] = (i == 0) ? 255 : (i == 1 ? 192 : 128);
        }
    }
};
