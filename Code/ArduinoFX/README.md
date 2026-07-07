# ArduinoFX v2 — Guitar Multi-Effect for Raspberry Pi Pico 2

A compact, self-contained guitar effects processor built for the **Raspberry Pi Pico 2
(RP2350)** using the Arduino IDE. Audio comes in through a **PCM1808** 24-bit I2S ADC,
runs through a chain of up to 4 simultaneous effects (DSP algorithms ported from
[GuitarPico](https://github.com/profdc9/GuitarPico)), and goes out through a
**PCM5102A** 24-bit I2S DAC. A 1.3" SH1106 OLED and 4 buttons are the whole interface.

It also runs unchanged on a Pico 1 (RP2040).

**Only two pieces of software to install: the arduino-pico board package and the U8g2
library. No other libraries.** I2S and preset storage use what's built into the core.

## Effects

Noise Gate, Compressor, Overdrive, Distortion, Chorus, Flanger, Phaser, Tremolo,
Delay (up to 1.3 s), Reverb — any 4 at once, in any order you place them in the chain.

## Hardware

| Part | Notes |
|---|---|
| Raspberry Pi Pico 2 | Pico 1 also works |
| PCM1808 ADC module | the common blue board; default jumpers = I2S slave mode |
| PCM5102A DAC module | the common purple GY-PCM5102 board |
| SH1106 1.3" OLED, I2C | address 0x3C |
| 4 × momentary push buttons | wired GPIO → GND, internal pull-ups used |

### Wiring — PCM1808 ADC (guitar input)

| PCM1808 module pin | Pico 2 pin | Why |
|---|---|---|
| VCC | 3V3 (or 5 V if the module has a regulator — check your board) | power |
| GND | GND | ground |
| **SCK** | **GP9** | **system clock 6.4 MHz — the ADC is silent without this!** |
| BCK | GP10 | I2S bit clock |
| LRC | GP11 | I2S word clock (must be BCK pin + 1 — PIO hardware rule) |
| OUT | GP12 | I2S data → Pico |

Plug the guitar into the module's **LEFT** input (a mono TS plug in a stereo jack lands
on left automatically). The firmware sums L+R, so either channel works.

Module configuration: MD0 = MD1 = LOW (slave mode) and FMT = LOW (I2S) — this is the
factory default on the common modules; if yours has solder pads, leave them alone.

### Wiring — PCM5102A DAC (output to amp)

| PCM5102A module pin | Pico 2 pin | Why |
|---|---|---|
| VIN | 3V3 | power |
| GND | GND | ground |
| SCK | **GND** | DAC generates its own master clock from BCK |
| BCK | GP26 | I2S bit clock |
| LRCK | GP27 | I2S word clock (BCK pin + 1) |
| DIN | GP28 | I2S data ← Pico |

Solder jumpers on the back of the purple module: **1(FLT)=L, 2(DEMP)=L, 3(XSMT)=H,
4(FMT)=L**. Most boards ship this way, but check — XSMT=L mutes the DAC completely.

### Wiring — OLED and buttons

| Item | Pico 2 pin |
|---|---|
| OLED SDA | GP4 |
| OLED SCL | GP5 |
| OLED VCC / GND | 3V3 / GND |
| Button 1 | GP0 → GND |
| Button 2 | GP1 → GND |
| Button 3 | GP2 → GND |
| Button 4 | GP3 → GND |

## Software setup (Arduino IDE)

1. **File → Preferences → Additional Boards Manager URLs**, add:
   `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json`
2. **Tools → Board → Boards Manager**, search *pico*, install
   **"Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III** — version **4.0 or newer**
   (older versions don't support the Pico 2).
3. **Tools → Manage Libraries**, search and install **U8g2** (by olikraus).
4. **Tools → Board →** *Raspberry Pi Pico 2*. Leave every other Tools option at default
   (CPU speed doesn't matter — the sketch sets 192 MHz itself; Flash Size default is fine).
5. Open `ArduinoFX.ino`, hold **BOOTSEL** while plugging the Pico in, then **Upload**.

## First power-on test — do these in order

1. **Display**: you should see the "ArduinoFX" splash, then the main screen with slot
   tabs `1:FREE 2:CLN 3:RHY 4:LED`. No display → check SDA/SCL swapped, 3V3, address 0x3C.
2. **Input**: stay on slot 1 (FREE = clean passthrough) and play the guitar. The **IN
   level bar at the bottom must bounce** while you play. If it doesn't move, the problem
   is on the ADC side — check GP9→SCK first (most common miss), then BCK/LRC/OUT order.
3. **Output**: with the IN bar moving, you should hear clean guitar from the DAC. If the
   bar moves but there's no sound, the problem is on the DAC side — check the XSMT
   jumper (must be H), SCK tied to GND, and BCK/LRCK/DIN order.
4. Press button 4 (LEAD slot) — you should hear gated distortion with delay and reverb.

The USB serial port (115200) prints a startup line reporting whether both I2S engines
started, useful if something is miswired.

## Controls

**Normal mode** — buttons 1–4 select slots: 1 = FREE PLAY (editable),
2 = CLEAN, 3 = RHYTHM, 4 = LEAD.

**Hold button 1** on the FREE slot to enter **edit mode**. The first row is the global
**Input Gain**; below it are the 4 chain positions (effect type + each parameter):

| Action | Effect |
|---|---|
| B1 / B2 short press | move between rows (Input Gain, then effect type + each parameter across all 4 positions) |
| B3 / B4 short press | change the value; on a "Type:" row this swaps which effect sits in that position |
| B2 / B3 / B4 long press | save the current chain into slot 2 / 3 / 4 |
| B1 long press | exit edit mode (also saves the Input Gain setting) |

Each effect type can be used once per chain (they share DSP state otherwise); the type
selector automatically skips types already used elsewhere.

Saved presets and the Input Gain survive power-off (stored in the last flash sector via
EEPROM emulation — expect a tiny audio blip at the moment you save, that's the flash write).

## Setting the Input Gain — works with BOTH active and passive pickups

The unity-gain buffer in front of the ADC handles impedance, but doesn't boost level, so a
**passive** pickup would otherwise be quiet. **Input Gain** fixes this in software: it is
applied to the ADC's full-resolution sample *before* the DSP stage, so boosting a weak
signal adds essentially no noise.

To set it, hold B1 to enter edit mode (it opens on the Input Gain row) and watch the **IN
meter** while you play hard:

- **Active pickups (hot):** leave it at **1.00x** (they already drive the ADC well). If the
  meter pegs the far right even at 1.00x, your pickups are very hot — add a 2:1 resistor
  divider after the buffer's C2.
- **Passive pickups (quiet):** raise the gain until hard strumming **fills most of the
  meter but doesn't peg** the far right. Typically 2x–6x. Pegging = ADC clipping (crackle).

Then hold B1 to exit (this saves the setting). You only do this once per guitar.

## Specs

| | |
|---|---|
| Sample rate | 25 kHz, 24-bit converters, 14-bit DSP path (GuitarPico algorithms) |
| Round-trip latency | ≈ 5–6 ms |
| CPU | Core 1 dedicated to audio, Core 0 to UI; 192 MHz (exact-divider audio clocks) |
| Delay memory | 1.31 s shared delay line |

## Troubleshooting

| Symptom | Check |
|---|---|
| No display | SDA/SCL swapped; OLED is SH1106 not SSD1306 (this sketch expects SH1106) |
| IN meter never moves | GP9 → SCK missing (no ADC clock); guitar in the RIGHT jack of a broken module; module power |
| IN meter moves, no sound | XSMT jumper on DAC must be H; DAC SCK must be GND; BCK/LRCK/DIN order |
| Distorted/crackling always | ADC input overloaded (pad the input) or BCK/LRC swapped on one converter |
| Ticking noise | long jumper wires on the I2S lines — keep them short, common ground between modules |
| Compile error "Pico 2 not found" | arduino-pico package older than 4.0 |
