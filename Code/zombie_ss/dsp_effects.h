// dsp_effects.h - Zombi SS DSP Effect Implementations
// Ported from GuitarPico algorithms, adapted for 44.1kHz 16-bit processing

#ifndef ZOMBI_DSP_EFFECTS_H
#define ZOMBI_DSP_EFFECTS_H

#include <Arduino.h>
#include <cmath>
#include "config.h"

// ============================================================
// Sine Wavetable (1024 entries, Q15 format)
// ============================================================
extern int16_t g_sineTable[WAVE_TABLE_SIZE];
void generateSineTable();

inline int16_t sineTableLookup(uint32_t phase) {
    return g_sineTable[phase & WAVE_TABLE_MASK];
}

// ============================================================
// Circular Audio Buffer (shared across delay-based effects)
// ============================================================
extern int16_t g_circBuf[];
extern int16_t g_circBufClean[];
extern volatile uint32_t g_circBufPos;

inline void circBufWrite(int16_t processed, int16_t clean) {
    uint32_t pos = (g_circBufPos + 1) & CIRC_BUF_MASK;
    g_circBuf[pos] = processed;
    g_circBufClean[pos] = clean;
    g_circBufPos = pos;
}

inline int16_t circBufRead(uint32_t offset) {
    return g_circBuf[(g_circBufPos - offset) & CIRC_BUF_MASK];
}

inline int16_t circBufReadClean(uint32_t offset) {
    return g_circBufClean[(g_circBufPos - offset) & CIRC_BUF_MASK];
}

// ============================================================
// Filter coefficient helpers
// ============================================================
inline float nyquistOmega(uint16_t freq) {
    return (float)freq * (2.0f * MATH_PI_F / (float)SAMPLE_RATE);
}

inline float alphaValue(float omega, uint16_t Q_x100) {
    return sinf(omega) * 50.0f / (float)Q_x100;
}

inline int32_t floatToQ15(float x) {
    return (int32_t)(Q15_ONE * x + 0.5f);
}

inline int16_t q15Trunc(int32_t x) {
    return (int16_t)(x >> Q15_SHIFT);
}

inline int16_t clipSample(int32_t s) {
    if (s > SAMPLE_MAX) return SAMPLE_MAX;
    if (s < SAMPLE_MIN) return SAMPLE_MIN;
    return (int16_t)s;
}

// ============================================================
// Effect Type Enumeration
// ============================================================
enum EffectType {
    FX_NONE = 0,
    FX_NOISEGATE,
    FX_DISTORTION,
    FX_OVERDRIVE,
    FX_COMPRESSOR,
    FX_DELAY,
    FX_REVERB,
    FX_CHORUS,
    FX_FLANGER,
    FX_PHASER,
    FX_TREMOLO,
    FX_VIBRATO,
    FX_WAH,
    FX_AUTOWAH,
    FX_ENVELOPE,
    FX_RING_MOD,
    FX_LOWPASS,
    FX_HIGHPASS,
    FX_BANDPASS,
    FX_PITCHSHIFT,
    FX_OCTAVE,
    FX_BACKWARDS,
    FX_WHAMMY,
    FX_TYPE_COUNT
};

const char* effectName(EffectType t);

// ============================================================
// Effect Parameter Definition
// ============================================================
struct ParamDef {
    const char* name;
    int32_t minVal;
    int32_t maxVal;
    int32_t defaultVal;
};

// ============================================================
// Base Effect Class
// ============================================================
class EffectBase {
public:
    bool enabled = true;
    EffectType type = FX_NONE;

    virtual ~EffectBase() {}
    virtual int16_t process(int16_t sample) = 0;
    virtual void reset() {}
    virtual int getParamCount() const { return 0; }
    virtual const ParamDef* getParamDefs() const { return nullptr; }
    virtual int32_t getParam(int idx) const { return 0; }
    virtual void setParam(int idx, int32_t val) {}
};

// ============================================================
// Effect: None (Pass-through)
// ============================================================
class FxNone : public EffectBase {
public:
    FxNone() { type = FX_NONE; }
    int16_t process(int16_t sample) override { return sample; }
};

// ============================================================
// Effect: Noise Gate
// ============================================================
class FxNoiseGate : public EffectBase {
public:
    int32_t threshold = 200;    // 0-8192
    int32_t response = 2;       // 1-3

    FxNoiseGate() { type = FX_NOISEGATE; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t envelope = 0;
};

// ============================================================
// Effect: Distortion (Priority)
// ============================================================
class FxDistortion : public EffectBase {
public:
    int32_t gain = 128;         // 1-255
    int32_t noiseGate = 0;      // 0-255
    int32_t offset = 0;         // 0-255

    FxDistortion() { type = FX_DISTORTION; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t lowThresh = 0, highThresh = 0, offsetVal = 0;
    bool dirty = true;
    void recalc();
};

// ============================================================
// Effect: Overdrive
// ============================================================
class FxOverdrive : public EffectBase {
public:
    int32_t threshold = 64;     // 1-255
    int32_t amplitude = 192;    // 1-255

    FxOverdrive() { type = FX_OVERDRIVE; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t x0 = 0, y0 = 0, y0x0 = 0, y01 = 0;
    bool dirty = true;
    void recalc();
};

// ============================================================
// Effect: Compressor
// ============================================================
class FxCompressor : public EffectBase {
public:
    int32_t attack = 40;        // 1-511
    int32_t release = 400;      // 1-511
    int32_t atkThresh = 200;    // 0-32767
    int32_t rlsThresh = 3000;   // 0-32767

    FxCompressor() { type = FX_COMPRESSOR; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t compGain = 4096;
    int32_t level = 0;
    uint32_t skip = 0;
};

// ============================================================
// Effect: Delay (Priority)
// ============================================================
class FxDelay : public EffectBase {
public:
    int32_t delaySamples = 22050; // ~500ms at 44.1kHz
    int32_t feedback = 128;       // 0-255 echo reduction

    FxDelay() { type = FX_DELAY; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;
};

// ============================================================
// Effect: Reverb / Room (Priority)
// ============================================================
class FxReverb : public EffectBase {
public:
    // Multi-tap delay reverb inspired by GuitarPico Room effect
    int32_t tap1Samples = 3307;   // ~75ms early reflection
    int32_t tap1Amp = 200;        // 0-255
    int32_t tap2Samples = 7517;   // ~170ms
    int32_t tap2Amp = 150;        // 0-255
    int32_t tap3Samples = 13313;  // ~302ms late reflection
    int32_t tap3Amp = 100;        // 0-255
    int32_t mix = 160;            // 0-255 wet/dry mix

    FxReverb() { type = FX_REVERB; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;
};

// ============================================================
// Effect: Chorus (Priority)
// ============================================================
class FxChorus : public EffectBase {
public:
    int32_t speed = 70;          // LFO speed (1-4095)
    int32_t modulation = 32;     // Depth (0-255)
    int32_t delaySamples = 512;  // Base delay
    int32_t mixVal = 200;        // Wet/dry (0-255)

    FxChorus() { type = FX_CHORUS; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    uint32_t sineCounter = 0;
    uint32_t sineCounterInc = 0;
    int32_t lastSpeed = -1;
};

// ============================================================
// Effect: Flanger
// ============================================================
class FxFlanger : public EffectBase {
public:
    int32_t speed = 32;          // LFO speed
    int32_t modulation = 255;    // Depth
    int32_t delaySamples = 300;  // Base delay (~7ms)
    int32_t feedback = 128;      // 0-255

    FxFlanger() { type = FX_FLANGER; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    uint32_t sineCounter = 0;
    uint32_t sineCounterInc = 0;
    int32_t lastSpeed = -1;
};

// ============================================================
// Effect: Phaser
// ============================================================
#define PHASER_MAX_STAGES 8

class FxPhaser : public EffectBase {
public:
    int32_t freq1 = 300;        // Low allpass freq
    int32_t freq2 = 600;        // High allpass freq
    int32_t Q = 200;            // Filter Q x100
    int32_t speed = 60;         // LFO speed
    int32_t stages = 4;         // 2-8 allpass stages
    int32_t mixVal = 128;       // Wet/dry

    FxPhaser() { type = FX_PHASER; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    uint32_t sineCounter = 0;
    uint32_t sineCounterInc = 0;
    int32_t lastSpeed = -1;
    int32_t lastFreq1 = -1, lastFreq2 = -1, lastQ = -1;
    int32_t filta1 = 0, filta2 = 0;
    int32_t filta1_i1 = 0, filta1_i2 = 0;
    int32_t sDly1[PHASER_MAX_STAGES] = {};
    int32_t sDly2[PHASER_MAX_STAGES] = {};
    int32_t fDly1[PHASER_MAX_STAGES] = {};
    int32_t fDly2[PHASER_MAX_STAGES] = {};
};

// ============================================================
// Effect: Tremolo
// ============================================================
class FxTremolo : public EffectBase {
public:
    int32_t frequency = 6;       // 1-32 Hz
    int32_t modulation = 128;    // Depth 0-255

    FxTremolo() { type = FX_TREMOLO; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    uint32_t sineCounter = 0;
    uint32_t sineCounterInc = 0;
    int32_t lastFreq = -1;
};

// ============================================================
// Effect: Vibrato
// ============================================================
class FxVibrato : public EffectBase {
public:
    int32_t frequency = 6;       // 1-32 Hz
    int32_t modulation = 128;    // Depth 0-255
    int32_t delaySamples = 80;   // Base delay

    FxVibrato() { type = FX_VIBRATO; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    uint32_t sineCounter = 0;
    uint32_t sineCounterInc = 0;
    int32_t lastFreq = -1;
};

// ============================================================
// Effect: Wah
// ============================================================
class FxWah : public EffectBase {
public:
    int32_t freq1 = 200;        // Low freq
    int32_t freq2 = 900;        // High freq
    int32_t Q = 400;            // Filter Q x100
    int32_t position = 0;       // Wah position 0-255

    FxWah() { type = FX_WAH; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t lastF1 = -1, lastF2 = -1, lastQ = -1;
    int32_t filtb0 = 0, filta1 = 0, filta2 = 0;
    int32_t a1_i1 = 0, a1_i2 = 0;
    int32_t sDly1 = 0, sDly2 = 0, fDly1 = 0, fDly2 = 0;
};

// ============================================================
// Effect: Auto-Wah
// ============================================================
class FxAutoWah : public EffectBase {
public:
    int32_t freq1 = 200;
    int32_t freq2 = 900;
    int32_t Q = 400;
    int32_t speed = 60;

    FxAutoWah() { type = FX_AUTOWAH; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    uint32_t sineCounter = 0;
    uint32_t sineCounterInc = 0;
    int32_t lastSpeed = -1;
    int32_t lastF1 = -1, lastF2 = -1, lastQ = -1;
    int32_t filtb0 = 0, filta1 = 0, filta2 = 0;
    int32_t a1_i1 = 0, a1_i2 = 0;
    int32_t sDly1 = 0, sDly2 = 0, fDly1 = 0, fDly2 = 0;
};

// ============================================================
// Effect: Envelope Filter
// ============================================================
class FxEnvelope : public EffectBase {
public:
    int32_t freq1 = 200;
    int32_t freq2 = 1500;
    int32_t Q = 400;
    int32_t sensitivity = 2;    // 1-4
    int32_t response = 2;       // 1-3
    int32_t reverse = 0;

    FxEnvelope() { type = FX_ENVELOPE; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t lastF1 = -1, lastF2 = -1, lastQ = -1;
    int32_t filtb0 = 0, filta1 = 0, filta2 = 0;
    int32_t a1_i1 = 0, a1_i2 = 0;
    int32_t sDly1 = 0, sDly2 = 0, fDly1 = 0, fDly2 = 0;
    int32_t envAccum = 0;
};

// ============================================================
// Effect: Ring Modulator
// ============================================================
class FxRingMod : public EffectBase {
public:
    int32_t speed = 60;
    int32_t sineMix = 0;        // 0=ring mod, 1=sine mix

    FxRingMod() { type = FX_RING_MOD; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    uint32_t sineCounter = 0;
    uint32_t sineCounterInc = 0;
    int32_t lastSpeed = -1;
};

// ============================================================
// Effect: Lowpass Filter
// ============================================================
class FxLowpass : public EffectBase {
public:
    int32_t frequency = 1000;   // 100-10000 Hz
    int32_t Q = 100;            // Q x100

    FxLowpass() { type = FX_LOWPASS; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t lastFreq = -1, lastQ = -1;
    int32_t fb0 = 0, fb1 = 0, fa1 = 0, fa2 = 0;
    int32_t sDly1 = 0, sDly2 = 0, fDly1 = 0, fDly2 = 0;
};

// ============================================================
// Effect: Highpass Filter
// ============================================================
class FxHighpass : public EffectBase {
public:
    int32_t frequency = 400;
    int32_t Q = 100;

    FxHighpass() { type = FX_HIGHPASS; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t lastFreq = -1, lastQ = -1;
    int32_t fb0 = 0, fb1 = 0, fa1 = 0, fa2 = 0;
    int32_t sDly1 = 0, sDly2 = 0, fDly1 = 0, fDly2 = 0;
};

// ============================================================
// Effect: Bandpass Filter
// ============================================================
class FxBandpass : public EffectBase {
public:
    int32_t frequency = 400;
    int32_t Q = 100;

    FxBandpass() { type = FX_BANDPASS; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t lastFreq = -1, lastQ = -1;
    int32_t fb0 = 0, fa1 = 0, fa2 = 0;
    int32_t sDly1 = 0, sDly2 = 0, fDly1 = 0, fDly2 = 0;
};

// ============================================================
// Effect: Pitch Shift
// ============================================================
class FxPitchShift : public EffectBase {
public:
    int32_t shiftSamples = 800;
    int32_t rate = 4096;        // 4096 = unison
    int32_t balance = 255;

    FxPitchShift() { type = FX_PITCHSHIFT; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t samplesCount = 0;
    int32_t ps2 = 0, ps12 = 0, ps32 = 0;
    int32_t ps4096 = 0, ps8192 = 0, psScale = 0;
    int32_t lastShift = -1;
    void recalc();
};

// ============================================================
// Effect: Octave
// ============================================================
class FxOctave : public EffectBase {
public:
    int32_t rectify = 0;        // 0-1
    int32_t multiplier = 2;     // 1-99

    FxOctave() { type = FX_OCTAVE; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t sampleAvg = 0;
    int32_t sampleAvg2 = 0;
};

// ============================================================
// Effect: Backwards
// ============================================================
class FxBackwards : public EffectBase {
public:
    int32_t bufSamples = 8000;  // ~180ms at 44.1kHz
    int32_t balance = 255;

    FxBackwards() { type = FX_BACKWARDS; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    uint32_t counter = 0;
};

// ============================================================
// Effect: Whammy
// ============================================================
class FxWhammy : public EffectBase {
public:
    int32_t whammySamples = 800;
    int32_t adjust = 128;
    int32_t upOrDown = 0;       // 0=down, 1=up

    FxWhammy() { type = FX_WHAMMY; }

    int16_t process(int16_t sample) override;
    void reset() override;
    int getParamCount() const override;
    const ParamDef* getParamDefs() const override;
    int32_t getParam(int idx) const override;
    void setParam(int idx, int32_t val) override;

private:
    int32_t samplesCount = 0;
    int32_t whammyRate = 4096;
    int32_t ws2 = 0, ws12 = 0, ws32 = 0;
    int32_t ws4096 = 0, ws8192 = 0, wsScale = 0;
    int32_t lastWs = -1;
    void recalc();
};

// ============================================================
// Effect Factory
// ============================================================
EffectBase* createEffect(EffectType t);

#endif // ZOMBI_DSP_EFFECTS_H
