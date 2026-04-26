# GuitarPico Audio Pipeline — Technical Report
## Replicating the Signal Path on RP2040 with Arduino Audio Tools + Arduino IDE

---

## 1. Hardware Signal Path Overview

```
Guitar (high-Z output)
    │
    ├─ C1 (100nF)  ← AC coupling, blocks DC from guitar pickups
    │
    ├─ R1 (1MΩ) to +9V  ┐
    ├─ R2 (1MΩ) to GND  ┘ ← Voltage divider sets vBias = 4.5V for single-supply op-amp
    │
    └─► TL071 (U1) — unity gain buffer (pin 2 tied to pin 6)
            │
           C2 (10µF) ← AC coupling strips the 4.5V DC bias off the output
            │
            ▼
      [ADC input stage — needs 0–3.3V biasing network before GPIO 26]
            │
            ▼
      RP2040 ADC — GPIO 26 — 12-bit, 25 kHz
            │
            ▼
      DSP Effects Chain (fixed-point, in ISR)
            │
            ▼
      4-bit R-2R PWM DAC — GPIO 12–15
            │
           [RC low-pass filter]
            │
            ▼
         Audio Output
```

---

## 2. The Input Buffer Circuit (TL071)

### Purpose
Guitar pickups have high output impedance (100 kΩ–1 MΩ). Connecting them directly to any ADC loads down the signal and causes frequency-dependent attenuation. The TL071 buffer presents near-infinite input impedance (~1 TΩ typical) and drives the ADC with near-zero output impedance.

### How It Works
| Component | Value | Role |
|-----------|-------|------|
| C1 | 100 nF | Blocks DC from guitar, passes AC audio |
| R1 | 1 MΩ | Top half of bias divider |
| R2 | 1 MΩ | Bottom half of bias divider |
| U1 | TL071 | Unity-gain voltage follower |
| C2 | 10 µF | Blocks the 4.5 V DC bias from output |

**vBias = 9V × (R2 / R1+R2) = 4.5V** — this sets the op-amp's operating point midway in the supply rail for maximum headroom.

The TL071 is wired as a voltage follower: inverting input (pin 2) connected directly to output (pin 6). Gain = 1. The circuit simply buffers the guitar signal at low impedance.

### After C2
The output after C2 is a pure AC audio signal centred at 0 V. Before it reaches GPIO 26 you **must** add a DC bias of ~1.65 V (half of 3.3 V) so the signal sits in the middle of the ADC's input range. A simple 1 MΩ / 1 MΩ divider from 3.3 V to GND with a 100 nF coupling cap achieves this.

### Replication Notes
- The TL071 runs on ±15 V or single-supply up to +36 V. On 9 V single supply it works well.
- You can substitute TL072 (dual), TL081, NE5532, or MCP6002 (3.3 V single-supply — eliminates the need for a separate 9 V rail entirely).
- MCP6002 on 3.3 V: replace R1/R2 with 100 kΩ each (vBias = 1.65 V), C1 stays 100 nF, C2 stays 10 µF, and the output feeds directly into GPIO 26 with no additional biasing needed.

---

## 3. RP2040 ADC Configuration

**File:** `Code/guitarpico/gpico/src/guitarpico.h` and `main.cpp`

| Parameter | Value |
|-----------|-------|
| Input pin | GPIO 26 (ADC channel 0) |
| Control pot pin | GPIO 27 (ADC channel 1) |
| Sample rate | 25,000 Hz |
| ADC clock divider | 100 (~480 kHz ADC clock) |
| Resolution | 12-bit (0–4095) |
| Internal precision | 16384 units (14-bit fixed-point) |

### Initialisation sequence
```c
adc_init();
adc_gpio_init(26);
adc_gpio_init(27);
adc_set_clkdiv(100);
adc_set_round_robin(0);   // manual channel select, not round-robin
adc_select_input(0);
adc_run(true);            // free-running continuous conversion
```

### Timing: Hardware Alarm (NOT DMA)
Sampling is driven by a hardware timer alarm firing every **40 µs** (25 kHz).  
Inside the ISR, `adc_hw->result` is read directly (no FIFO, no DMA).

```c
// Inside alarm ISR — fires every 40 µs
uint16_t raw = adc_hw->result;                      // 0–4095
int32_t s    = (raw - 2048) * (16384 / 4096);       // centre and scale to ±8192

// DC removal — slow IIR high-pass
sample_avg = (sample_avg * 511) / 512 + s;
s -= (sample_avg / 512);

// Hard clamp
if (s >  8191) s =  8191;
if (s < -8192) s = -8192;
```

---

## 4. DSP Effects Chain

**Files:** `dsp.h`, `dsp.c`

### Architecture
- Up to **16 cascaded effect units**
- Each unit reads from a configurable **source unit** (routing matrix — you can chain, split, and mix)
- Processing happens entirely within the 40 µs timer ISR — **no buffering, pure real-time**
- Word length: **15-bit signed fixed-point** throughout (range ±16384)
- **No floating point** — all arithmetic is integer

### Signal Flow
```c
dsp_unit_result[0] = sample;               // raw input
for (int i = 0; i < 16; i++) {
    dsp_unit_result[i+1] = dsp_process(
        dsp_unit_result[source_unit[i]],   // selectable input
        &dsp_parms[i],
        &dsp_units[i]
    );
}
return dsp_unit_result[16];                // final output
```

### Available Effects (25 total)

| # | Effect | Category |
|---|--------|----------|
| 1 | Noise Gate | Dynamics |
| 2 | Delay / Echo | Time |
| 3 | Room Reverb | Time |
| 4 | Combiner / Mixer | Routing |
| 5 | Bandpass Filter | Filter |
| 6 | Lowpass Filter | Filter |
| 7 | Highpass Filter | Filter |
| 8 | Allpass Filter | Filter |
| 9 | Tremolo | Modulation |
| 10 | Vibrato | Modulation |
| 11 | Wah | Filter+Mod |
| 12 | Auto-Wah | Filter+Mod |
| 13 | Envelope Filter | Filter+Mod |
| 14 | Distortion | Gain |
| 15 | Overdrive | Gain |
| 16 | Compressor | Dynamics |
| 17 | Ring Modulator | Modulation |
| 18 | Flanger | Modulation |
| 19 | Chorus | Modulation |
| 20 | Phaser | Filter |
| 21 | Backwards | Time |
| 22 | Pitch Shift | Pitch |
| 23 | Whammy | Pitch |
| 24 | Octave | Distortion |
| 25 | Sine Synth | Synthesis |

### IIR Filters (Bandpass / Lowpass / Highpass / Allpass)
- 2nd-order bilinear transform
- State variables: `sampledly1, sampledly2, filtdly1, filtdly2`
- Coefficients recalculated only when frequency or Q changes

### Modulation LFO
- 1024-entry sine wavetable (`table_sine[]` in `waves.c`)
- 32-bit phase accumulator
- Configurable 0–4000 Hz range

### Circular Buffers
- `sample_circ_buf[32768]` — processed audio history (for delay, reverb, backwards, pitch shift)
- `sample_circ_buf_clean[32768]` — pre-effects audio history
- Each = 32 KB, giving **1.31 seconds** of audio history at 25 kHz

---

## 5. PWM DAC Output

**Pins:** GPIO 12–15  
**Method:** 4-bit R-2R resistor ladder driven by 4 PWM outputs

### R-2R Ladder Wiring
```
GPIO 15 (MSB) ─── 1 kΩ ───┐
GPIO 14       ─── 2 kΩ ───┤──── Audio Out ──── RC filter ──── Output jack
GPIO 13       ─── 4 kΩ ───┤
GPIO 12 (LSB) ─── 8 kΩ ───┘
                           │
                          GND
```
Resistor values can be exact multiples or use standard R-2R values (e.g. 10k/20k).

### PWM Configuration
```c
// All 4 pins configured identically:
pwm_config cfg = pwm_get_default_config();
pwm_config_set_wrap(&cfg, 0x3FF);       // wrap = 1023
pwm_config_set_clkdiv(&cfg, 1.0f);      // full speed, no division
pwm_init(slice, &cfg, true);
```

### Sample Output (every 40 µs in ISR)
```c
// Scale DSP output (±8192) to PWM range (0–1023)
next_sample = (s + 8192) / 16;

// Write to both channels of each slice
pwm_set_both_levels(dac_pwm_b3_slice_num, next_sample, next_sample);
pwm_set_both_levels(dac_pwm_b1_slice_num, next_sample, next_sample);
```

### Post-DAC Filtering
Add a simple RC low-pass filter on the output to remove PWM switching noise:
- R = 1 kΩ, C = 10 nF → fc ≈ 16 kHz (just above audio band)
- Follow with the output coupling capacitor to block DC

---

## 6. Pitch Detection

**Files:** `pitch.h`, `pitch.c`

- Zero-crossing edge detection with hysteresis (±256 units)
- Autocorrelation over the circular sample buffer
- 64 autocorrelation peaks tracked
- Frequency range: ~33 Hz (C1) to ~1.4 kHz
- 60-note lookup table: C1 (33 Hz) through B5 (988 Hz)
- MIDI note = note_no + 24
- Silence threshold: `mag_avg < 20480`

---

## 7. Control Input (Potentiometers)

- GPIO 27 is the ADC mux input
- GPIO 16, 17, 18 are 3-bit MUX selector lines
- 8 analogue control inputs multiplexed through a single ADC channel
- Sampled in alternate ISR calls (interleaved with audio sampling)
- Results stored in `control_samples[8]`

---

## 8. Audio Quality Summary

| Parameter | Value |
|-----------|-------|
| Sample rate | 25 kHz |
| ADC resolution | 12-bit |
| DAC resolution | 10-bit effective (4-bit R-2R PWM) |
| Internal precision | 15-bit fixed-point |
| Latency | ~40 µs (1 sample) |
| Max audio frequency | ~12 kHz (Nyquist) |
| Delay buffer depth | 1.31 seconds |

---

## 9. Replication with Arduino Audio Tools + Arduino IDE

### Recommended Library
**Arduino Audio Tools** by pschatzmann:  
https://github.com/pschatzmann/arduino-audio-tools

### Equivalent Pipeline in Arduino Audio Tools

#### ADC Input
```cpp
#include "AudioTools.h"

AnalogAudioStream adc;
AudioInfo info(25000, 1, 16);  // 25kHz, mono, 16-bit

auto cfg = adc.defaultConfig(RX_MODE);
cfg.copyFrom(info);
cfg.adc_pin = 26;              // GPIO 26
adc.begin(cfg);
```

#### PWM DAC Output (R-2R ladder)
Arduino Audio Tools does not directly drive a 4-pin R-2R ladder. Options:

**Option A — Use the built-in PWM output (single pin, filtered)**
```cpp
PWMAudioOutput pwm;
auto cfg = pwm.defaultConfig();
cfg.copyFrom(info);
cfg.start_pin = 12;            // first PWM pin
pwm.begin(cfg);
```
Then wire that single pin through an RC filter to the output jack.

**Option B — Replicate the R-2R manually in the timer ISR**  
Write directly to `pwm_set_both_levels()` in a hardware alarm callback exactly as the original does. This is the most faithful replication.

**Option C — Use an external I2S DAC (PCM5102, UDA1334)**  
Higher quality output, supported natively by Arduino Audio Tools:
```cpp
I2SStream dac;
auto cfg = dac.defaultConfig(TX_MODE);
cfg.copyFrom(info);
cfg.pin_bck  = 14;
cfg.pin_ws   = 15;
cfg.pin_data = 13;
dac.begin(cfg);
```

#### Effects Processing
```cpp
#include "AudioEffects.h"

AudioEffectStream effects(adc);
effects.addEffect(new AudioEffectDistortion(0.5f));
effects.addEffect(new AudioEffectDelay(25000, 0.4f));  // 1s delay

StreamCopy copier(pwm, effects);

void loop() {
    copier.copy();
}
```

Or port the original fixed-point DSP functions directly — they are self-contained C functions that operate on a single `int32_t` sample. They require no RP2040-specific code and will compile unchanged under Arduino IDE.

#### Porting the Original DSP Functions
The original `dsp.c` functions have this signature:
```c
int32_t dsp_process(int32_t sample, dsp_parm *dp, dsp_unit *du);
```
They use only integer arithmetic and the two circular buffers. To port:

1. Copy `dsp.c`, `dsp.h`, `waves.c`, `pitch.c`, `pitch.h` into your Arduino sketch folder.
2. In `dsp.h`, remove any Pico SDK includes — replace with `<stdint.h>` and `<string.h>`.
3. Allocate the circular buffers in global scope (they are 32 KB each — fits comfortably in RP2040's 264 KB SRAM).
4. Call `dsp_process_all_units(sample)` from your audio callback.

#### Complete Arduino Sketch Structure
```cpp
#include "AudioTools.h"

AnalogAudioStream adc;
PWMAudioOutput    dac;
AudioInfo         info(25000, 1, 16);

// from original GuitarPico:
extern "C" {
  #include "dsp.h"
  #include "pitch.h"
}

int16_t buffer[256];

void setup() {
    initialize_dsp();
    initialize_pitch();

    auto adcCfg = adc.defaultConfig(RX_MODE);
    adcCfg.copyFrom(info);
    adcCfg.adc_pin = 26;
    adc.begin(adcCfg);

    auto dacCfg = dac.defaultConfig();
    dacCfg.copyFrom(info);
    dacCfg.start_pin = 12;
    dac.begin(dacCfg);
}

void loop() {
    int n = adc.readBytes((uint8_t*)buffer, sizeof(buffer));
    int samples = n / 2;
    for (int i = 0; i < samples; i++) {
        int32_t s = buffer[i];
        s = dsp_process_all_units(s);
        buffer[i] = (int16_t)s;
    }
    dac.write((uint8_t*)buffer, samples * 2);
}
```

---

## 10. Key Files in This Repository

| File | Purpose |
|------|---------|
| `Code/guitarpico/gpico/src/guitarpico.h` | All pin and constant definitions |
| `Code/guitarpico/gpico/src/main.cpp` | Init, timer ISR, ADC read, PWM write |
| `Code/guitarpico/gpico/src/dsp.h` | Effect parameter structures (25 effects) |
| `Code/guitarpico/gpico/src/dsp.c` | All effect algorithm implementations |
| `Code/guitarpico/gpico/src/pitch.h` | Pitch detection interface + note table |
| `Code/guitarpico/gpico/src/pitch.c` | Autocorrelation pitch analysis |
| `Code/guitarpico/gpico/src/waves.c` | 1024-entry sine wavetable |
| `Code/guitarpico/CMakeLists.txt` | Build configuration |

---

## 11. Bill of Materials for Buffer Circuit

| Reference | Part | Value | Notes |
|-----------|------|-------|-------|
| U1 | TL071CP | — | Single JFET op-amp, DIP-8 |
| C1 | Film capacitor | 100 nF | Input coupling |
| C2 | Electrolytic | 10 µF / 16 V | Output coupling, observe polarity |
| R1 | Metal film | 1 MΩ | Bias divider top |
| R2 | Metal film | 1 MΩ | Bias divider bottom |
| R3 | Metal film | 1 kΩ | (optional) ADC series protection |
| C3 | Ceramic | 100 nF | Power supply decoupling on U1 pin 7 |

**Power supply:** 9 V battery or regulated supply. The TL071 draws ~1.8 mA quiescent.

**3.3 V single-supply alternative:** Replace U1 with MCP6002, change R1/R2 to 100 kΩ, power from RP2040's 3.3 V rail. Output feeds GPIO 26 directly — no additional biasing needed.

---

## 12. ADC Input Biasing for RP2040

The RP2040 ADC input must be kept within **0–3.3 V**. After C2, the signal is AC only (centred at 0 V) and may clip the ADC on negative half-cycles.

Add this between C2 output and GPIO 26:

```
C2 output ──── 100 kΩ ────┬──── GPIO 26
                           │
                         100 kΩ
                           │
                         3.3 V
```

This creates a 1.65 V bias. The 100 nF shown for C1 already blocks DC, so the combined effect is the guitar AC signal riding on a 1.65 V DC rail — exactly what the RP2040 ADC expects. The software then removes the DC digitally using the IIR high-pass filter in the ISR.

---

*Report generated from codebase analysis of GuitarPico — RP2040-based guitar effects pedal.*
