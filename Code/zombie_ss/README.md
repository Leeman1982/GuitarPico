# Zombi SS - Guitar Multi-Effect Processor

**RP2350 dual-core guitar multi-effect processor with PCM5102 24-bit DAC output.**

Inspired by [GuitarPico](https://github.com/Leeman1982/GuitarPico) by Daniel Marks.

## Hardware

| Component | Details |
|-----------|---------|
| MCU | RP2350 (Dual-core ARM Cortex-M33 @ 150MHz) |
| DAC | PCM5102 24-bit I2S Stereo DAC |
| Display | SH1106 1.3" OLED 128x64 (I2C) |
| Input | 4x4 Matrix Keypad (integrated with OLED module) |
| Audio In | ADC0 (GPIO26) - guitar signal via preamp |
| Sample Rate | 44,100 Hz |
| Bit Depth | 16-bit processing, 24-bit DAC output |

## Pin Configuration

```
I2S DAC (PCM5102):
  GPIO 16 -> BCK (Bit Clock)
  GPIO 17 -> LRCK/WS (Word Select)  [must be BCK+1]
  GPIO 18 -> DIN (Data)

ADC Input:
  GPIO 26 -> Guitar signal (via preamp circuit)

I2C OLED (SH1106):
  GPIO 4  -> SDA
  GPIO 5  -> SCL

4x4 Keypad:
  GPIO 6-9   -> Rows (R1-R4, active-low scan)
  GPIO 10-13 -> Columns (C1-C4, input pullup)

Status LED:
  GPIO 25
```

## Effects (23 Total)

### Priority Effects
- **Distortion** - Hard-clip distortion with gain, noise gate, DC offset
- **Chorus** - LFO-modulated delay with wet/dry mix
- **Delay** - Echo/delay with feedback control
- **Reverb** - Multi-tap room reverb (3 configurable reflections)

### Full Effect List
| Effect | Parameters |
|--------|-----------|
| None | Pass-through |
| Noise Gate | Threshold, Response |
| Distortion | Gain, NoiseGate, Offset |
| Overdrive | Threshold, Amplitude |
| Compressor | Attack, Release, AtkThresh, RlsThresh |
| Delay | Time (samples), Feedback |
| Reverb | 3x Tap Time/Amplitude, Mix |
| Chorus | Speed, Modulation, Delay, Mix |
| Flanger | Speed, Modulation, Delay, Feedback |
| Phaser | Freq1, Freq2, Q, Speed, Stages, Mix |
| Tremolo | Rate, Depth |
| Vibrato | Rate, Depth, Delay |
| Wah | Freq1, Freq2, Q, Position |
| Auto-Wah | Freq1, Freq2, Q, Speed |
| Envelope Filter | Freq1, Freq2, Q, Sensitivity, Response, Reverse |
| Ring Modulator | Speed, SineMix |
| Low-Pass Filter | Frequency, Q |
| High-Pass Filter | Frequency, Q |
| Band-Pass Filter | Frequency, Q |
| Pitch Shift | Samples, Rate, Balance |
| Octave | Rectify, Multiplier |
| Backwards | Samples, Balance |
| Whammy | Samples, Adjust, UpOrDown |

## Architecture

### Dual-Core Design
- **Core 0**: Real-time audio processing
  - ADC sampling at 44.1kHz
  - DSP effect chain (up to 8 cascaded effects)
  - I2S output to PCM5102 DAC
  - DC offset removal
  - Circular buffer management

- **Core 1**: User interface
  - SH1106 OLED display rendering at 30fps
  - 4x4 keypad scanning with debouncing
  - Menu system navigation
  - Preset save/load management
  - LED heartbeat

### Keypad Layout
```
[FX1]   [FX2]   [FX3]   [UP]
[FX4]   [FX5]   [FX6]   [DOWN]
[SAVE]  [LOAD]  [TOGGL] [ENTER]
[BACK]  [PREV]  [NEXT]  [MENU]
```

- **FX1-FX6**: Toggle individual effect slots on/off
- **UP/DOWN**: Navigate menus and adjust values
- **ENTER**: Confirm selection / enter edit mode
- **MENU**: Change effect type for selected slot
- **TOGGLE**: Enable/disable selected effect
- **SAVE/LOAD**: Preset management
- **BACK**: Go back / toggle global bypass
- **PREV/NEXT**: Fine parameter adjustment

## Presets

- 10 user preset slots stored in flash
- Auto-save of last-used configuration
- Named presets with alphanumeric editor
- Presets persist across power cycles

## Building

### Arduino IDE
1. Install [Earle Philhower's Arduino-Pico core](https://github.com/earlephilhower/arduino-pico)
2. Select your RP2350 board under Tools -> Board
3. Open `zombie_ss.ino`
4. Upload

### PlatformIO
```bash
cd Code/zombie_ss
pio run
pio run -t upload
```

## PCM5102 DAC Wiring

Connect the PCM5102 breakout module:
```
PCM5102     RP2350
VCC    -->  3.3V or 5V
GND    -->  GND
BCK    -->  GPIO 16
LCK    -->  GPIO 17
DIN    -->  GPIO 18
```

**Solder jumper configuration on PCM5102 module:**
- FLT -> L (Normal filter)
- DMP -> L (De-emphasis off)
- XMT -> H (Output enabled)
- FMT -> L (I2S format)

## License

Effect algorithms based on GuitarPico by Daniel Marks (zlib license).
