// dsp_effects.cpp - Zombi SS DSP Effect Implementations
// Algorithms ported from GuitarPico (Daniel Marks), adapted for 44.1kHz/16-bit
// Original GuitarPico: 25kHz/15-bit, this version: 44.1kHz/16-bit (Q15)

#include "dsp_effects.h"

// ============================================================
// Global Sine Wavetable
// ============================================================
int16_t g_sineTable[WAVE_TABLE_SIZE];

void generateSineTable() {
    for (int i = 0; i < WAVE_TABLE_SIZE; i++) {
        g_sineTable[i] = (int16_t)(32767.0f * sinf(2.0f * MATH_PI_F * (float)i / (float)WAVE_TABLE_SIZE));
    }
}

// ============================================================
// Circular Buffer
// ============================================================
int16_t g_circBuf[CIRC_BUF_SIZE];
int16_t g_circBufClean[CIRC_BUF_SIZE];
volatile uint32_t g_circBufPos = 0;

// ============================================================
// Effect Name Lookup
// ============================================================
static const char* const s_effectNames[] = {
    "None", "NoiseGate", "Distortion", "Overdrive", "Compressor",
    "Delay", "Reverb", "Chorus", "Flanger", "Phaser",
    "Tremolo", "Vibrato", "Wah", "AutoWah", "Envelope",
    "Ring Mod", "LowPass", "HighPass", "BandPass", "PitchShift",
    "Octave", "Backwards", "Whammy"
};

const char* effectName(EffectType t) {
    if (t < FX_TYPE_COUNT) return s_effectNames[t];
    return "Unknown";
}

// ====================================================================
//  NOISE GATE
// ====================================================================
int16_t FxNoiseGate::process(int16_t sample) {
    int32_t absSample = abs((int32_t)sample);
    switch (response) {
        case 1:  envelope = (envelope * 127) / 128 + absSample; break;
        case 2:  envelope = (envelope * 255) / 256 + absSample; break;
        default: envelope = (envelope * 511) / 512 + absSample; break;
    }
    int32_t envFilt = envelope >> (6 + response);
    return (envFilt > threshold) ? sample : 0;
}

void FxNoiseGate::reset() { envelope = 0; }

static const ParamDef s_ngParams[] = {
    {"Threshold", 1, 8192, 200},
    {"Response",  1, 3, 2}
};
int FxNoiseGate::getParamCount() const { return 2; }
const ParamDef* FxNoiseGate::getParamDefs() const { return s_ngParams; }
int32_t FxNoiseGate::getParam(int i) const {
    switch (i) { case 0: return threshold; case 1: return response; } return 0;
}
void FxNoiseGate::setParam(int i, int32_t v) {
    switch (i) { case 0: threshold = v; break; case 1: response = constrain(v,1,3); break; }
}

// ====================================================================
//  DISTORTION (Priority)
// ====================================================================
void FxDistortion::recalc() {
    if (!dirty) return;
    dirty = false;
    lowThresh = -((int32_t)noiseGate) * (SAMPLE_MAX / 255);
    highThresh = ((int32_t)noiseGate) * (SAMPLE_MAX / 255);
    offsetVal = ((int32_t)offset) * (SAMPLE_MAX / 255);
}

int16_t FxDistortion::process(int16_t sample) {
    recalc();
    int32_t s = sample;
    // Noise gate zone
    if (s > lowThresh && s < highThresh) s = 0;
    // Apply gain + offset, then hard clip
    s = ((s + offsetVal) * ((int32_t)gain + 32)) / 32;
    return clipSample(s);
}

void FxDistortion::reset() { dirty = true; }

static const ParamDef s_distParams[] = {
    {"Gain",      1, 255, 128},
    {"NoiseGate", 0, 255, 0},
    {"Offset",    0, 255, 0}
};
int FxDistortion::getParamCount() const { return 3; }
const ParamDef* FxDistortion::getParamDefs() const { return s_distParams; }
int32_t FxDistortion::getParam(int i) const {
    switch (i) { case 0: return gain; case 1: return noiseGate; case 2: return offset; } return 0;
}
void FxDistortion::setParam(int i, int32_t v) {
    dirty = true;
    switch (i) { case 0: gain = v; break; case 1: noiseGate = v; break; case 2: offset = v; break; }
}

// ====================================================================
//  OVERDRIVE
// ====================================================================
void FxOverdrive::recalc() {
    if (!dirty) return;
    dirty = false;
    x0 = (int32_t)threshold * (SAMPLE_MAX / 255);
    y0 = (int32_t)amplitude * (SAMPLE_MAX / 255);
    if (x0 < 1) x0 = 1;
    y0x0 = (y0 * Q15_ONE) / x0;
    int32_t denom = (2 * SAMPLE_MAX) - x0;
    if (denom < 1) denom = 1;
    y01 = (((2 * SAMPLE_MAX) - y0) * Q15_ONE) / denom;
}

int16_t FxOverdrive::process(int16_t sample) {
    recalc();
    int32_t s = abs((int32_t)sample);
    if (s <= x0) {
        s = q15Trunc(s * y0x0);
    } else {
        s = q15Trunc((s - x0) * y01) + y0;
    }
    if (s > SAMPLE_MAX) s = SAMPLE_MAX;
    return (sample < 0) ? (int16_t)(-s) : (int16_t)s;
}

void FxOverdrive::reset() { dirty = true; }

static const ParamDef s_ovrParams[] = {
    {"Threshold", 1, 255, 64},
    {"Amplitude", 1, 255, 192}
};
int FxOverdrive::getParamCount() const { return 2; }
const ParamDef* FxOverdrive::getParamDefs() const { return s_ovrParams; }
int32_t FxOverdrive::getParam(int i) const {
    switch (i) { case 0: return threshold; case 1: return amplitude; } return 0;
}
void FxOverdrive::setParam(int i, int32_t v) {
    dirty = true;
    switch (i) { case 0: threshold = v; break; case 1: amplitude = v; break; }
}

// ====================================================================
//  COMPRESSOR
// ====================================================================
int16_t FxCompressor::process(int16_t sample) {
    int32_t s = ((int32_t)sample * compGain) / 4096;
    if (s > SAMPLE_MAX) {
        s = SAMPLE_MAX;
        compGain = (compGain * (4096 - release)) / 4096;
    } else if (s < SAMPLE_MIN) {
        s = SAMPLE_MIN;
        compGain = (compGain * (4096 - release)) / 4096;
    }
    level = (level * 511) / 512 + abs(s);
    if ((++skip) >= 4) {
        skip = 0;
        int32_t nl = level / 512;
        if (nl > rlsThresh)
            compGain = (compGain * (4096 - release)) / 4096;
        else if (nl < atkThresh) {
            compGain = (compGain * (4096 + attack)) / 4096;
            if (compGain > 16384) compGain = 16384;
        }
    }
    if (compGain < 4096) compGain = 4096;
    return clipSample(s);
}

void FxCompressor::reset() { compGain = 4096; level = 0; skip = 0; }

static const ParamDef s_compParams[] = {
    {"Attack",    1, 511, 40},
    {"Release",   1, 511, 400},
    {"AtkThresh", 0, 32767, 200},
    {"RlsThresh", 0, 32767, 3000}
};
int FxCompressor::getParamCount() const { return 4; }
const ParamDef* FxCompressor::getParamDefs() const { return s_compParams; }
int32_t FxCompressor::getParam(int i) const {
    switch (i) { case 0: return attack; case 1: return release;
                 case 2: return atkThresh; case 3: return rlsThresh; } return 0;
}
void FxCompressor::setParam(int i, int32_t v) {
    switch (i) { case 0: attack = v; break; case 1: release = v; break;
                 case 2: atkThresh = v; break; case 3: rlsThresh = v; break; }
}

// ====================================================================
//  DELAY (Priority)
// ====================================================================
int16_t FxDelay::process(int16_t sample) {
    int32_t delayed = circBufRead(delaySamples);
    int32_t s = ((int32_t)sample + (delayed * (int32_t)feedback) / 256) / 2;
    return clipSample(s);
}

void FxDelay::reset() {}

static const ParamDef s_dlyParams[] = {
    {"Time",     1, 65535, 22050},
    {"Feedback", 0, 255, 128}
};
int FxDelay::getParamCount() const { return 2; }
const ParamDef* FxDelay::getParamDefs() const { return s_dlyParams; }
int32_t FxDelay::getParam(int i) const {
    switch (i) { case 0: return delaySamples; case 1: return feedback; } return 0;
}
void FxDelay::setParam(int i, int32_t v) {
    switch (i) { case 0: delaySamples = constrain(v, 1, (int32_t)CIRC_BUF_SIZE-1); break;
                 case 1: feedback = v; break; }
}

// ====================================================================
//  REVERB / ROOM (Priority)
// ====================================================================
int16_t FxReverb::process(int16_t sample) {
    int32_t wet = 0;
    int32_t count = 0;
    if (tap1Amp > 0) { wet += circBufReadClean(tap1Samples) * tap1Amp; count++; }
    if (tap2Amp > 0) { wet += circBufReadClean(tap2Samples) * tap2Amp; count++; }
    if (tap3Amp > 0) { wet += circBufReadClean(tap3Samples) * tap3Amp; count++; }
    if (count > 0) wet /= (count * 256);
    int32_t s = ((int32_t)sample * (255 - mix) + wet * mix) / 256;
    return clipSample(s);
}

void FxReverb::reset() {}

static const ParamDef s_revParams[] = {
    {"Tap1Time", 1, 65535, 3307},
    {"Tap1Amp",  0, 255, 200},
    {"Tap2Time", 1, 65535, 7517},
    {"Tap2Amp",  0, 255, 150},
    {"Tap3Time", 1, 65535, 13313},
    {"Tap3Amp",  0, 255, 100},
    {"Mix",      0, 255, 160}
};
int FxReverb::getParamCount() const { return 7; }
const ParamDef* FxReverb::getParamDefs() const { return s_revParams; }
int32_t FxReverb::getParam(int i) const {
    switch (i) {
        case 0: return tap1Samples; case 1: return tap1Amp;
        case 2: return tap2Samples; case 3: return tap2Amp;
        case 4: return tap3Samples; case 5: return tap3Amp;
        case 6: return mix;
    } return 0;
}
void FxReverb::setParam(int i, int32_t v) {
    switch (i) {
        case 0: tap1Samples = constrain(v, 1, (int32_t)CIRC_BUF_SIZE-1); break;
        case 1: tap1Amp = v; break;
        case 2: tap2Samples = constrain(v, 1, (int32_t)CIRC_BUF_SIZE-1); break;
        case 3: tap2Amp = v; break;
        case 4: tap3Samples = constrain(v, 1, (int32_t)CIRC_BUF_SIZE-1); break;
        case 5: tap3Amp = v; break;
        case 6: mix = v; break;
    }
}

// ====================================================================
//  CHORUS (Priority)
// ====================================================================
int16_t FxChorus::process(int16_t sample) {
    if (speed != lastSpeed) {
        lastSpeed = speed;
        sineCounterInc = speed;
    }
    sineCounter += sineCounterInc;
    int32_t sineVal = sineTableLookup((sineCounter & 0xFFFF00) / (0xFFFF0 / WAVE_TABLE_SIZE));
    int32_t modVal = ((sineVal * modulation) + Q15_ONE * 256) / 512;

    uint32_t delayOff = ((uint32_t)delaySamples * (uint32_t)modVal);
    int32_t frac = delayOff & (Q15_ONE - 1);
    delayOff >>= Q15_SHIFT;

    // Linear interpolation between clean buffer samples
    int32_t s1 = circBufReadClean(delayOff);
    int32_t s2 = circBufReadClean(delayOff + 1);
    int32_t newSample = (s1 * (Q15_ONE - 1 - frac) + s2 * frac) >> Q15_SHIFT;

    int32_t out = (newSample * (int32_t)mixVal + (int32_t)sample * (int32_t)(255 - mixVal)) / 256;
    return clipSample(out);
}

void FxChorus::reset() { sineCounter = 0; lastSpeed = -1; }

static const ParamDef s_chorParams[] = {
    {"Speed",      1, 4095, 70},
    {"Modulation", 0, 255, 32},
    {"Delay",      1, 65535, 512},
    {"Mix",        0, 255, 200}
};
int FxChorus::getParamCount() const { return 4; }
const ParamDef* FxChorus::getParamDefs() const { return s_chorParams; }
int32_t FxChorus::getParam(int i) const {
    switch (i) { case 0: return speed; case 1: return modulation;
                 case 2: return delaySamples; case 3: return mixVal; } return 0;
}
void FxChorus::setParam(int i, int32_t v) {
    switch (i) { case 0: speed = v; break; case 1: modulation = v; break;
                 case 2: delaySamples = v; break; case 3: mixVal = v; break; }
}

// ====================================================================
//  FLANGER
// ====================================================================
int16_t FxFlanger::process(int16_t sample) {
    if (speed != lastSpeed) {
        lastSpeed = speed;
        sineCounterInc = speed;
    }
    sineCounter += sineCounterInc;
    int32_t sineVal = sineTableLookup((sineCounter & 0xFFFF00) / (0xFFFF0 / WAVE_TABLE_SIZE));
    int32_t modVal = ((sineVal * modulation) + Q15_ONE * 256) / 512;
    uint32_t delayOff = ((uint32_t)delaySamples * (uint32_t)modVal) >> Q15_SHIFT;

    int32_t s = (circBufRead(delayOff) * (int32_t)feedback +
                 (int32_t)sample * (int32_t)(255 - feedback)) / 256;
    return clipSample(s);
}

void FxFlanger::reset() { sineCounter = 0; lastSpeed = -1; }

static const ParamDef s_flngParams[] = {
    {"Speed",      1, 4095, 32},
    {"Modulation", 0, 255, 255},
    {"Delay",      1, 65535, 300},
    {"Feedback",   0, 255, 128}
};
int FxFlanger::getParamCount() const { return 4; }
const ParamDef* FxFlanger::getParamDefs() const { return s_flngParams; }
int32_t FxFlanger::getParam(int i) const {
    switch (i) { case 0: return speed; case 1: return modulation;
                 case 2: return delaySamples; case 3: return feedback; } return 0;
}
void FxFlanger::setParam(int i, int32_t v) {
    switch (i) { case 0: speed = v; break; case 1: modulation = v; break;
                 case 2: delaySamples = v; break; case 3: feedback = v; break; }
}

// ====================================================================
//  PHASER
// ====================================================================
int16_t FxPhaser::process(int16_t sample) {
    if (speed != lastSpeed) {
        lastSpeed = speed;
        sineCounterInc = speed / 2;
    }
    // Recalc filter coefficients if params changed
    if (freq1 != lastFreq1 || freq2 != lastFreq2 || Q != lastQ) {
        lastFreq1 = freq1; lastFreq2 = freq2; lastQ = Q;
        float w1 = nyquistOmega(freq1);
        float w2 = nyquistOmega(freq2);
        if (w1 > w2) { float t = w1; w1 = w2; w2 = t; }
        float a = alphaValue(w1, Q);
        float bfpa0 = 0.999f / (1.0f + a);
        filta1_i1 = filta1 = floatToQ15(-2.0f * cosf(w1) * bfpa0);
        filta1_i2 = floatToQ15(-2.0f * cosf(w2) * bfpa0);
        filta2 = floatToQ15((1.0f - a) * bfpa0);
    }

    sineCounter += sineCounterInc;
    int32_t sineVal = Q15_ONE - 1 - abs(sineTableLookup((sineCounter & 0xFFFF0) / (0xFFFF0 / WAVE_TABLE_SIZE)));
    filta1 = filta1_i1 + ((filta1_i2 - filta1_i1) * sineVal) / Q15_ONE;

    int32_t filtout = sample;
    int32_t stg = (stages > PHASER_MAX_STAGES) ? PHASER_MAX_STAGES : stages;
    for (int32_t s = 0; s < stg; s++) {
        int32_t last = filtout;
        filtout = filta2 * (last - fDly2[s])
                + filta1 * (sDly1[s] - fDly1[s])
                + sDly2[s] * floatToQ15(0.999f);
        filtout = q15Trunc(filtout);
        sDly2[s] = sDly1[s]; sDly1[s] = last;
        fDly2[s] = fDly1[s]; fDly1[s] = filtout;
    }
    int32_t out = (filtout * (int32_t)mixVal + (int32_t)sample * (int32_t)(255 - mixVal)) / 256;
    return clipSample(out);
}

void FxPhaser::reset() {
    sineCounter = 0; lastSpeed = -1;
    lastFreq1 = lastFreq2 = lastQ = -1;
    memset(sDly1, 0, sizeof(sDly1)); memset(sDly2, 0, sizeof(sDly2));
    memset(fDly1, 0, sizeof(fDly1)); memset(fDly2, 0, sizeof(fDly2));
}

static const ParamDef s_phaserParams[] = {
    {"Freq1",  100, 2000, 300},
    {"Freq2",  100, 2000, 600},
    {"Q",      50, 999, 200},
    {"Speed",  1, 4095, 60},
    {"Stages", 2, 8, 4},
    {"Mix",    0, 255, 128}
};
int FxPhaser::getParamCount() const { return 6; }
const ParamDef* FxPhaser::getParamDefs() const { return s_phaserParams; }
int32_t FxPhaser::getParam(int i) const {
    switch (i) { case 0: return freq1; case 1: return freq2; case 2: return Q;
                 case 3: return speed; case 4: return stages; case 5: return mixVal; } return 0;
}
void FxPhaser::setParam(int i, int32_t v) {
    switch (i) { case 0: freq1 = v; break; case 1: freq2 = v; break; case 2: Q = v; break;
                 case 3: speed = v; break; case 4: stages = constrain(v,2,8); break; case 5: mixVal = v; break; }
}

// ====================================================================
//  TREMOLO
// ====================================================================
int16_t FxTremolo::process(int16_t sample) {
    if (frequency != lastFreq) {
        lastFreq = frequency;
        sineCounterInc = ((uint32_t)frequency * 65536) / SAMPLE_RATE;
    }
    sineCounter += sineCounterInc;
    int32_t sineVal = sineTableLookup((sineCounter & 0xFFFF) / (65536 / WAVE_TABLE_SIZE));
    int32_t modVal = ((sineVal * modulation) + Q15_ONE * 256) / 512;
    int32_t s = ((int32_t)sample * modVal) / Q15_ONE;
    return clipSample(s);
}

void FxTremolo::reset() { sineCounter = 0; lastFreq = -1; }

static const ParamDef s_tremParams[] = {
    {"Rate", 1, 32, 6},
    {"Depth", 0, 255, 128}
};
int FxTremolo::getParamCount() const { return 2; }
const ParamDef* FxTremolo::getParamDefs() const { return s_tremParams; }
int32_t FxTremolo::getParam(int i) const {
    switch (i) { case 0: return frequency; case 1: return modulation; } return 0;
}
void FxTremolo::setParam(int i, int32_t v) {
    switch (i) { case 0: frequency = v; break; case 1: modulation = v; break; }
}

// ====================================================================
//  VIBRATO
// ====================================================================
int16_t FxVibrato::process(int16_t sample) {
    if (frequency != lastFreq) {
        lastFreq = frequency;
        sineCounterInc = ((uint32_t)frequency * 65536) / SAMPLE_RATE;
    }
    sineCounter += sineCounterInc;
    int32_t sineVal = sineTableLookup((sineCounter & 0xFFFF) / (65536 / WAVE_TABLE_SIZE));
    int32_t modVal = ((sineVal * modulation) + Q15_ONE * 256) / 512;

    uint32_t delayOff = ((uint32_t)delaySamples * (uint32_t)modVal);
    int32_t frac = delayOff & (Q15_ONE - 1);
    delayOff >>= Q15_SHIFT;

    int32_t s1 = circBufReadClean(delayOff);
    int32_t s2 = circBufReadClean(delayOff + 1);
    int32_t out = (s1 * (Q15_ONE - 1 - frac) + s2 * frac) >> Q15_SHIFT;
    return clipSample(out);
}

void FxVibrato::reset() { sineCounter = 0; lastFreq = -1; }

static const ParamDef s_vibParams[] = {
    {"Rate",  1, 32, 6},
    {"Depth", 0, 255, 128},
    {"Delay", 1, 65535, 80}
};
int FxVibrato::getParamCount() const { return 3; }
const ParamDef* FxVibrato::getParamDefs() const { return s_vibParams; }
int32_t FxVibrato::getParam(int i) const {
    switch (i) { case 0: return frequency; case 1: return modulation; case 2: return delaySamples; } return 0;
}
void FxVibrato::setParam(int i, int32_t v) {
    switch (i) { case 0: frequency = v; break; case 1: modulation = v; break; case 2: delaySamples = v; break; }
}

// ====================================================================
//  WAH
// ====================================================================
int16_t FxWah::process(int16_t sample) {
    if (freq1 != lastF1 || freq2 != lastF2 || Q != lastQ) {
        lastF1 = freq1; lastF2 = freq2; lastQ = Q;
        float w1 = nyquistOmega(freq1);
        float w2 = nyquistOmega(freq2);
        if (w1 > w2) { float t = w1; w1 = w2; w2 = t; }
        float a = alphaValue(w2, Q);
        float bfpa0 = 1.0f / (1.0f + a);
        filtb0 = floatToQ15(a * bfpa0);
        a1_i1 = filta1 = floatToQ15(-2.0f * cosf(w1) * bfpa0);
        a1_i2 = floatToQ15(-2.0f * cosf(w2) * bfpa0);
        filta2 = floatToQ15((1.0f - a) * bfpa0);
    }
    // Interpolate filter based on position (0-255 = pedal sweep)
    int32_t sineVal = sineTableLookup(position * (WAVE_TABLE_SIZE / 4) / 256);
    filta1 = a1_i1 + ((a1_i2 - a1_i1) * (Q15_ONE - 1 - sineVal)) / Q15_ONE;

    int32_t filtout = filtb0 * ((int32_t)sample - sDly2)
                    - filta1 * fDly1 - filta2 * fDly2;
    filtout = q15Trunc(filtout);
    sDly2 = sDly1; sDly1 = sample;
    fDly2 = fDly1; fDly1 = filtout;
    return clipSample(filtout);
}

void FxWah::reset() {
    lastF1 = lastF2 = lastQ = -1;
    sDly1 = sDly2 = fDly1 = fDly2 = 0;
}

static const ParamDef s_wahParams[] = {
    {"Freq1",    100, 4000, 200},
    {"Freq2",    100, 4000, 900},
    {"Q",        50, 999, 400},
    {"Position", 0, 255, 0}
};
int FxWah::getParamCount() const { return 4; }
const ParamDef* FxWah::getParamDefs() const { return s_wahParams; }
int32_t FxWah::getParam(int i) const {
    switch (i) { case 0: return freq1; case 1: return freq2; case 2: return Q; case 3: return position; } return 0;
}
void FxWah::setParam(int i, int32_t v) {
    switch (i) { case 0: freq1 = v; break; case 1: freq2 = v; break; case 2: Q = v; break; case 3: position = v; break; }
}

// ====================================================================
//  AUTO-WAH
// ====================================================================
int16_t FxAutoWah::process(int16_t sample) {
    if (speed != lastSpeed) {
        lastSpeed = speed;
        sineCounterInc = speed / 2;
    }
    if (freq1 != lastF1 || freq2 != lastF2 || Q != lastQ) {
        lastF1 = freq1; lastF2 = freq2; lastQ = Q;
        float w1 = nyquistOmega(freq1);
        float w2 = nyquistOmega(freq2);
        if (w1 > w2) { float t = w1; w1 = w2; w2 = t; }
        float a = alphaValue(w2, Q);
        float bfpa0 = 1.0f / (1.0f + a);
        filtb0 = floatToQ15(a * bfpa0);
        a1_i1 = filta1 = floatToQ15(-2.0f * cosf(w1) * bfpa0);
        a1_i2 = floatToQ15(-2.0f * cosf(w2) * bfpa0);
        filta2 = floatToQ15((1.0f - a) * bfpa0);
    }
    sineCounter += sineCounterInc;
    int32_t sineVal = Q15_ONE - 1 - abs(sineTableLookup((sineCounter & 0xFFFF0) / (0xFFFF0 / WAVE_TABLE_SIZE)));
    filta1 = a1_i1 + ((a1_i2 - a1_i1) * sineVal) / Q15_ONE;

    int32_t filtout = filtb0 * ((int32_t)sample - sDly2)
                    - filta1 * fDly1 - filta2 * fDly2;
    filtout = q15Trunc(filtout);
    sDly2 = sDly1; sDly1 = sample;
    fDly2 = fDly1; fDly1 = filtout;
    return clipSample(filtout);
}

void FxAutoWah::reset() {
    sineCounter = 0; lastSpeed = -1;
    lastF1 = lastF2 = lastQ = -1;
    sDly1 = sDly2 = fDly1 = fDly2 = 0;
}

static const ParamDef s_awahParams[] = {
    {"Freq1", 100, 4000, 200},
    {"Freq2", 100, 4000, 900},
    {"Q",     50, 999, 400},
    {"Speed", 1, 4095, 60}
};
int FxAutoWah::getParamCount() const { return 4; }
const ParamDef* FxAutoWah::getParamDefs() const { return s_awahParams; }
int32_t FxAutoWah::getParam(int i) const {
    switch (i) { case 0: return freq1; case 1: return freq2; case 2: return Q; case 3: return speed; } return 0;
}
void FxAutoWah::setParam(int i, int32_t v) {
    switch (i) { case 0: freq1 = v; break; case 1: freq2 = v; break; case 2: Q = v; break; case 3: speed = v; break; }
}

// ====================================================================
//  ENVELOPE FILTER
// ====================================================================
int16_t FxEnvelope::process(int16_t sample) {
    if (freq1 != lastF1 || freq2 != lastF2 || Q != lastQ) {
        lastF1 = freq1; lastF2 = freq2; lastQ = Q;
        float w1 = nyquistOmega(freq1);
        float w2 = nyquistOmega(freq2);
        if (w1 > w2) { float t = w1; w1 = w2; w2 = t; }
        float a = alphaValue(w2, Q);
        float bfpa0 = 1.0f / (1.0f + a);
        filtb0 = floatToQ15(a * bfpa0);
        a1_i1 = filta1 = floatToQ15(-2.0f * cosf(w1) * bfpa0);
        a1_i2 = floatToQ15(-2.0f * cosf(w2) * bfpa0);
        filta2 = floatToQ15((1.0f - a) * bfpa0);
    }

    int32_t absSample = abs((int32_t)sample);
    switch (response) {
        case 1: envAccum = (envAccum * 127) / 128 + absSample; break;
        case 2: envAccum = (envAccum * 255) / 256 + absSample; break;
        default: envAccum = (envAccum * 511) / 512 + absSample; break;
    }
    int32_t envFilt = envAccum >> (6 + response);

    // Scale envelope to wavetable index
    int32_t maxEnv = SAMPLE_MAX >> (4 - sensitivity);
    if (envFilt > maxEnv) envFilt = maxEnv;
    uint32_t idx = (envFilt * (WAVE_TABLE_SIZE / 4)) / (maxEnv > 0 ? maxEnv : 1);

    int32_t sinVal = Q15_ONE - 1 - sineTableLookup(idx + (reverse ? 0 : (WAVE_TABLE_SIZE / 4)));
    filta1 = a1_i1 + ((a1_i2 - a1_i1) * sinVal) / Q15_ONE;

    int32_t filtout = filtb0 * ((int32_t)sample - sDly2)
                    - filta1 * fDly1 - filta2 * fDly2;
    filtout = q15Trunc(filtout);
    sDly2 = sDly1; sDly1 = sample;
    fDly2 = fDly1; fDly1 = filtout;
    return clipSample(filtout);
}

void FxEnvelope::reset() {
    lastF1 = lastF2 = lastQ = -1;
    sDly1 = sDly2 = fDly1 = fDly2 = 0;
    envAccum = 0;
}

static const ParamDef s_envParams[] = {
    {"Freq1",       100, 4000, 200},
    {"Freq2",       100, 4000, 1500},
    {"Q",           50, 999, 400},
    {"Sensitivity", 1, 4, 2},
    {"Response",    1, 3, 2},
    {"Reverse",     0, 1, 0}
};
int FxEnvelope::getParamCount() const { return 6; }
const ParamDef* FxEnvelope::getParamDefs() const { return s_envParams; }
int32_t FxEnvelope::getParam(int i) const {
    switch (i) { case 0: return freq1; case 1: return freq2; case 2: return Q;
                 case 3: return sensitivity; case 4: return response; case 5: return reverse; } return 0;
}
void FxEnvelope::setParam(int i, int32_t v) {
    switch (i) { case 0: freq1 = v; break; case 1: freq2 = v; break; case 2: Q = v; break;
                 case 3: sensitivity = v; break; case 4: response = v; break; case 5: reverse = v; break; }
}

// ====================================================================
//  RING MODULATOR
// ====================================================================
int16_t FxRingMod::process(int16_t sample) {
    if (speed != lastSpeed) {
        lastSpeed = speed;
        sineCounterInc = speed;
    }
    sineCounter += sineCounterInc;
    int32_t sineVal = sineTableLookup((sineCounter & 0xFFFF00) / (0xFFFF0 / WAVE_TABLE_SIZE));
    if (!sineMix) {
        sineVal *= 4;
        if (sineVal >= Q15_ONE - 1) sineVal = Q15_ONE - 1;
        if (sineVal < -Q15_ONE) sineVal = -Q15_ONE;
    }
    int32_t s = q15Trunc((int32_t)sample * sineVal);
    return clipSample(s);
}

void FxRingMod::reset() { sineCounter = 0; lastSpeed = -1; }

static const ParamDef s_ringParams[] = {
    {"Speed",   1, 4095, 60},
    {"SineMix", 0, 1, 0}
};
int FxRingMod::getParamCount() const { return 2; }
const ParamDef* FxRingMod::getParamDefs() const { return s_ringParams; }
int32_t FxRingMod::getParam(int i) const {
    switch (i) { case 0: return speed; case 1: return sineMix; } return 0;
}
void FxRingMod::setParam(int i, int32_t v) {
    switch (i) { case 0: speed = v; break; case 1: sineMix = v; break; }
}

// ====================================================================
//  LOWPASS FILTER
// ====================================================================
int16_t FxLowpass::process(int16_t sample) {
    if (frequency != lastFreq || Q != lastQ) {
        lastFreq = frequency; lastQ = Q;
        float w0 = nyquistOmega(frequency);
        float c0 = cosf(w0);
        float a = alphaValue(w0, Q);
        float bfpa0 = 1.0f / (1.0f + a);
        fb1 = floatToQ15((1.0f - c0) * bfpa0);
        fb0 = floatToQ15(0.5f * (1.0f - c0) * bfpa0);
        fa1 = floatToQ15(-2.0f * c0 * bfpa0);
        fa2 = floatToQ15((1.0f - a) * bfpa0);
    }
    int32_t filtout = fb0 * ((int32_t)sample + sDly2)
                    + fb1 * sDly1
                    - fa1 * fDly1 - fa2 * fDly2;
    filtout = q15Trunc(filtout);
    sDly2 = sDly1; sDly1 = sample;
    fDly2 = fDly1; fDly1 = filtout;
    return clipSample(filtout);
}

void FxLowpass::reset() {
    lastFreq = lastQ = -1;
    sDly1 = sDly2 = fDly1 = fDly2 = 0;
}

static const ParamDef s_lpParams[] = {
    {"Frequency", 100, 10000, 1000},
    {"Q",         50, 999, 100}
};
int FxLowpass::getParamCount() const { return 2; }
const ParamDef* FxLowpass::getParamDefs() const { return s_lpParams; }
int32_t FxLowpass::getParam(int i) const {
    switch (i) { case 0: return frequency; case 1: return Q; } return 0;
}
void FxLowpass::setParam(int i, int32_t v) {
    switch (i) { case 0: frequency = v; break; case 1: Q = v; break; }
}

// ====================================================================
//  HIGHPASS FILTER
// ====================================================================
int16_t FxHighpass::process(int16_t sample) {
    if (frequency != lastFreq || Q != lastQ) {
        lastFreq = frequency; lastQ = Q;
        float w0 = nyquistOmega(frequency);
        float c0 = cosf(w0);
        float a = alphaValue(w0, Q);
        float bfpa0 = 1.0f / (1.0f + a);
        fb1 = floatToQ15(-(1.0f + c0) * bfpa0);
        fb0 = floatToQ15(0.5f * (1.0f + c0) * bfpa0);
        fa1 = floatToQ15(-2.0f * c0 * bfpa0);
        fa2 = floatToQ15((1.0f - a) * bfpa0);
    }
    int32_t filtout = fb0 * ((int32_t)sample + sDly2)
                    + fb1 * sDly1
                    - fa1 * fDly1 - fa2 * fDly2;
    filtout = q15Trunc(filtout);
    sDly2 = sDly1; sDly1 = sample;
    fDly2 = fDly1; fDly1 = filtout;
    return clipSample(filtout);
}

void FxHighpass::reset() {
    lastFreq = lastQ = -1;
    sDly1 = sDly2 = fDly1 = fDly2 = 0;
}

static const ParamDef s_hpParams[] = {
    {"Frequency", 100, 10000, 400},
    {"Q",         50, 999, 100}
};
int FxHighpass::getParamCount() const { return 2; }
const ParamDef* FxHighpass::getParamDefs() const { return s_hpParams; }
int32_t FxHighpass::getParam(int i) const {
    switch (i) { case 0: return frequency; case 1: return Q; } return 0;
}
void FxHighpass::setParam(int i, int32_t v) {
    switch (i) { case 0: frequency = v; break; case 1: Q = v; break; }
}

// ====================================================================
//  BANDPASS FILTER
// ====================================================================
int16_t FxBandpass::process(int16_t sample) {
    if (frequency != lastFreq || Q != lastQ) {
        lastFreq = frequency; lastQ = Q;
        float w0 = nyquistOmega(frequency);
        float a = alphaValue(w0, Q);
        float bfpa0 = 1.0f / (1.0f + a);
        fb0 = floatToQ15(a * bfpa0);
        fa1 = floatToQ15(-2.0f * cosf(w0) * bfpa0);
        fa2 = floatToQ15((1.0f - a) * bfpa0);
    }
    int32_t filtout = fb0 * ((int32_t)sample - sDly2)
                    - fa1 * fDly1 - fa2 * fDly2;
    filtout = q15Trunc(filtout);
    sDly2 = sDly1; sDly1 = sample;
    fDly2 = fDly1; fDly1 = filtout;
    return clipSample(filtout);
}

void FxBandpass::reset() {
    lastFreq = lastQ = -1;
    sDly1 = sDly2 = fDly1 = fDly2 = 0;
}

static const ParamDef s_bpParams[] = {
    {"Frequency", 100, 10000, 400},
    {"Q",         50, 999, 100}
};
int FxBandpass::getParamCount() const { return 2; }
const ParamDef* FxBandpass::getParamDefs() const { return s_bpParams; }
int32_t FxBandpass::getParam(int i) const {
    switch (i) { case 0: return frequency; case 1: return Q; } return 0;
}
void FxBandpass::setParam(int i, int32_t v) {
    switch (i) { case 0: frequency = v; break; case 1: Q = v; break; }
}

// ====================================================================
//  PITCH SHIFT
// ====================================================================
void FxPitchShift::recalc() {
    if (shiftSamples == lastShift) return;
    lastShift = shiftSamples;
    ps2 = shiftSamples * 2;
    ps12 = shiftSamples / 2;
    ps32 = shiftSamples * 3 / 2;
    ps4096 = shiftSamples * 4096;
    ps8192 = shiftSamples * 8192;
    psScale = (shiftSamples > 0) ? (32768 / shiftSamples) : 1;
    samplesCount = ps4096;
}

int16_t FxPitchShift::process(int16_t sample) {
    recalc();
    samplesCount += (4096 - rate);
    if (samplesCount < 0) samplesCount += ps4096;
    if (samplesCount >= ps8192) samplesCount -= ps4096;

    int32_t cs = samplesCount / 4096;
    int32_t val;
    if (cs < ps12) {
        val = ((circBufReadClean(cs) * cs +
                circBufReadClean(cs + ps12) * (ps12 - cs)) * psScale) / 16384;
    } else if (cs < shiftSamples) {
        val = ((circBufReadClean(cs) * (shiftSamples - cs) +
                circBufReadClean(cs - ps12) * (cs - ps12)) * psScale) / 16384;
    } else if (cs < ps32) {
        val = ((circBufReadClean(cs) * (cs - shiftSamples) +
                circBufReadClean(cs + ps12) * (ps32 - cs)) * psScale) / 16384;
    } else {
        val = ((circBufReadClean(cs) * (ps2 - cs) +
                circBufReadClean(cs - ps12) * (cs - ps32)) * psScale) / 16384;
    }
    int32_t out = ((int32_t)sample * (255 - balance) + val * balance) / 256;
    return clipSample(out);
}

void FxPitchShift::reset() { samplesCount = 0; lastShift = -1; }

static const ParamDef s_psParams[] = {
    {"Samples", 1, 2048, 800},
    {"Rate",    1, 16384, 4096},
    {"Balance", 0, 255, 255}
};
int FxPitchShift::getParamCount() const { return 3; }
const ParamDef* FxPitchShift::getParamDefs() const { return s_psParams; }
int32_t FxPitchShift::getParam(int i) const {
    switch (i) { case 0: return shiftSamples; case 1: return rate; case 2: return balance; } return 0;
}
void FxPitchShift::setParam(int i, int32_t v) {
    switch (i) { case 0: shiftSamples = v; break; case 1: rate = v; break; case 2: balance = v; break; }
}

// ====================================================================
//  OCTAVE
// ====================================================================
int16_t FxOctave::process(int16_t sample) {
    int32_t s = sample;
    if (rectify) {
        s = abs(s);
        sampleAvg = (sampleAvg * 511) / 512 + s;
        s -= sampleAvg / 512;
    }
    if (multiplier > 1) {
        int32_t mv = s * multiplier;
        if (mv >= 0) {
            uint32_t rem = mv / (SAMPLE_MAX + 1);
            mv = mv % (SAMPLE_MAX + 1);
            s = (rem & 1) ? SAMPLE_MAX - mv : mv;
        } else {
            mv = -mv;
            uint32_t rem = mv / (SAMPLE_MAX + 1);
            mv = mv % (SAMPLE_MAX + 1);
            s = (rem & 1) ? -(SAMPLE_MAX - mv) : -mv;
        }
        sampleAvg2 = (sampleAvg2 * 511) / 512 + s;
        s -= sampleAvg2 / 512;
    }
    return clipSample(s);
}

void FxOctave::reset() { sampleAvg = sampleAvg2 = 0; }

static const ParamDef s_octParams[] = {
    {"Rectify",    0, 1, 0},
    {"Multiplier", 1, 99, 2}
};
int FxOctave::getParamCount() const { return 2; }
const ParamDef* FxOctave::getParamDefs() const { return s_octParams; }
int32_t FxOctave::getParam(int i) const {
    switch (i) { case 0: return rectify; case 1: return multiplier; } return 0;
}
void FxOctave::setParam(int i, int32_t v) {
    switch (i) { case 0: rectify = v; break; case 1: multiplier = v; break; }
}

// ====================================================================
//  BACKWARDS
// ====================================================================
int16_t FxBackwards::process(int16_t sample) {
    counter = (counter == 0) ? (uint32_t)bufSamples : (counter - 1);
    int32_t s = ((int32_t)sample * (255 - balance) +
                 (int32_t)circBufReadClean(counter) * balance) / 256;
    return clipSample(s);
}

void FxBackwards::reset() { counter = 0; }

static const ParamDef s_bkParams[] = {
    {"Samples", 1, 65535, 8000},
    {"Balance", 0, 255, 255}
};
int FxBackwards::getParamCount() const { return 2; }
const ParamDef* FxBackwards::getParamDefs() const { return s_bkParams; }
int32_t FxBackwards::getParam(int i) const {
    switch (i) { case 0: return bufSamples; case 1: return balance; } return 0;
}
void FxBackwards::setParam(int i, int32_t v) {
    switch (i) { case 0: bufSamples = v; break; case 1: balance = v; break; }
}

// ====================================================================
//  WHAMMY
// ====================================================================
void FxWhammy::recalc() {
    if (whammySamples == lastWs) return;
    lastWs = whammySamples;
    ws2 = whammySamples * 2;
    ws12 = whammySamples / 2;
    ws32 = whammySamples * 3 / 2;
    ws4096 = whammySamples * 4096;
    ws8192 = whammySamples * 8192;
    wsScale = (whammySamples > 0) ? (32768 / whammySamples) : 1;
    samplesCount = ws4096;
}

int16_t FxWhammy::process(int16_t sample) {
    recalc();
    // whammyRate is controlled externally (via adjust parameter)
    int32_t effRate = upOrDown ? (4096 - adjust) : (4096 + adjust);
    samplesCount += (4096 - effRate);
    if (samplesCount < 0) samplesCount += ws4096;
    if (samplesCount >= ws8192) samplesCount -= ws4096;

    int32_t cs = samplesCount / 4096;
    int32_t val;
    if (cs < ws12) {
        val = ((circBufReadClean(cs) * cs +
                circBufReadClean(cs + ws12) * (ws12 - cs)) * wsScale) / 16384;
    } else if (cs < whammySamples) {
        val = ((circBufReadClean(cs) * (whammySamples - cs) +
                circBufReadClean(cs - ws12) * (cs - ws12)) * wsScale) / 16384;
    } else if (cs < ws32) {
        val = ((circBufReadClean(cs) * (cs - whammySamples) +
                circBufReadClean(cs + ws12) * (ws32 - cs)) * wsScale) / 16384;
    } else {
        val = ((circBufReadClean(cs) * (ws2 - cs) +
                circBufReadClean(cs - ws12) * (cs - ws32)) * wsScale) / 16384;
    }
    return clipSample(val);
}

void FxWhammy::reset() { samplesCount = 0; lastWs = -1; }

static const ParamDef s_whParams[] = {
    {"Samples",  1, 2048, 800},
    {"Adjust",   1, 4000, 128},
    {"UpOrDown", 0, 1, 0}
};
int FxWhammy::getParamCount() const { return 3; }
const ParamDef* FxWhammy::getParamDefs() const { return s_whParams; }
int32_t FxWhammy::getParam(int i) const {
    switch (i) { case 0: return whammySamples; case 1: return adjust; case 2: return upOrDown; } return 0;
}
void FxWhammy::setParam(int i, int32_t v) {
    switch (i) { case 0: whammySamples = v; break; case 1: adjust = v; break; case 2: upOrDown = v; break; }
}

// ====================================================================
//  EFFECT FACTORY
// ====================================================================
EffectBase* createEffect(EffectType t) {
    switch (t) {
        case FX_NONE:        return new FxNone();
        case FX_NOISEGATE:   return new FxNoiseGate();
        case FX_DISTORTION:  return new FxDistortion();
        case FX_OVERDRIVE:   return new FxOverdrive();
        case FX_COMPRESSOR:  return new FxCompressor();
        case FX_DELAY:       return new FxDelay();
        case FX_REVERB:      return new FxReverb();
        case FX_CHORUS:      return new FxChorus();
        case FX_FLANGER:     return new FxFlanger();
        case FX_PHASER:      return new FxPhaser();
        case FX_TREMOLO:     return new FxTremolo();
        case FX_VIBRATO:     return new FxVibrato();
        case FX_WAH:         return new FxWah();
        case FX_AUTOWAH:     return new FxAutoWah();
        case FX_ENVELOPE:    return new FxEnvelope();
        case FX_RING_MOD:    return new FxRingMod();
        case FX_LOWPASS:     return new FxLowpass();
        case FX_HIGHPASS:    return new FxHighpass();
        case FX_BANDPASS:    return new FxBandpass();
        case FX_PITCHSHIFT:  return new FxPitchShift();
        case FX_OCTAVE:      return new FxOctave();
        case FX_BACKWARDS:   return new FxBackwards();
        case FX_WHAMMY:      return new FxWhammy();
        default:             return new FxNone();
    }
}
