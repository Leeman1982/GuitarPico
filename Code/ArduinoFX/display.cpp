#include "display.h"
#include "config.h"
#include <U8g2lib.h>
#include <Wire.h>
#include <stdio.h>
#include <string.h>

// SH1106 1.3" I2C — full frame buffer. Pin routing is done through Wire
// (setSDA/setSCL in displayInit); do NOT pass pins to the HW_I2C
// constructor — on arduino-pico that can silently fall back to bit-banged
// I2C on the wrong pins.
static U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset= */ U8X8_PIN_NONE);

static const char* const kSlotTabs[4] = { "FREE", "CLN", "RHY", "LED" };

void displayInit() {
    Wire.setSDA(PIN_SDA);
    Wire.setSCL(PIN_SCL);
    u8g2.setBusClock(OLED_I2C_HZ);
    u8g2.begin();
}

void displaySplash() {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_7x14B_tf);
    u8g2.drawStr((128 - u8g2.getStrWidth("ArduinoFX")) / 2, 24, "ArduinoFX");
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr((128 - u8g2.getStrWidth("RP2350 Guitar FX v2")) / 2, 40, "RP2350 Guitar FX v2");
    u8g2.sendBuffer();
}

// ── Helpers ───────────────────────────────────────────────────────────────────

static void drawBarGraph(int32_t value, int32_t minV, int32_t maxV, uint8_t y) {
    int32_t range = maxV - minV;
    if (range <= 0) range = 1;
    int32_t v = value - minV;
    if (v < 0) v = 0;
    uint8_t w = (uint8_t)((uint32_t)v * 118 / (uint32_t)range);
    if (w > 118) w = 118;
    u8g2.drawFrame(4, y, 120, 8);
    if (w > 0) u8g2.drawBox(5, y + 1, w, 6);
}

// ── Normal mode ───────────────────────────────────────────────────────────────
static void renderNormal(const AppState& s, EffectChain& chain) {
    u8g2.setFont(u8g2_font_5x7_tf);

    // Row 0 — slot tabs
    uint8_t x = 0;
    for (int i = 0; i < 4; i++) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%d:%s", i + 1, kSlotTabs[i]);
        uint8_t tw = u8g2.getStrWidth(buf);

        if ((uint8_t)i == s.activeSlot) {
            u8g2.setDrawColor(1);
            u8g2.drawBox(x, 0, tw + 4, 9);
            u8g2.setDrawColor(0);
            u8g2.drawStr(x + 2, 7, buf);
            u8g2.setDrawColor(1);
        } else {
            u8g2.drawStr(x + 2, 7, buf);
        }
        x += tw + 6;
    }

    // Separator
    u8g2.drawHLine(0, 10, 128);

    // Row 1 — effect chain names
    char chain_str[32] = "";
    for (int i = 0; i < CHAIN_LENGTH; i++) {
        if (i > 0) strncat(chain_str, ">", sizeof(chain_str) - strlen(chain_str) - 1);
        strncat(chain_str, chain.getEffectShortName(i), sizeof(chain_str) - strlen(chain_str) - 1);
    }
    u8g2.drawStr(0, 22, chain_str);

    // Row 2 — slot name
    u8g2.drawStr(0, 34, s.slots[s.activeSlot].name);

    // Row 3 — hint (slot 0 only)
    if (s.activeSlot == 0) {
        u8g2.setFont(u8g2_font_4x6_tf);
        u8g2.drawStr(0, 46, "Hold BTN1 to edit");
    }

    // Bottom — live input level meter (essential for first-time bring-up:
    // if this bar never moves while you play, the ADC side isn't working)
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(0, 63, "IN");
    int16_t pk = g_inPeak;
    if (pk < 0) pk = 0;
    uint8_t w = (uint8_t)((uint32_t)pk * 114 / (ADC_PREC_VALUE / 2));
    if (w > 114) w = 114;
    u8g2.drawFrame(12, 56, 116, 8);
    if (w > 0) u8g2.drawBox(13, 57, w, 6);
}

// ── Edit mode ─────────────────────────────────────────────────────────────────
static void renderEdit(const AppState& s, EffectChain& chain) {
    u8g2.setFont(u8g2_font_5x7_tf);

    // Title bar
    u8g2.drawStr(0, 7, "EDIT  SLOT 1:FREE");
    u8g2.drawHLine(0, 9, 128);

    uint8_t slot = s.editEffectIdx;
    uint8_t row  = s.editParamIdx;   // 0 = type row, 1..N = parameter N

    if (slot == EDIT_GLOBAL) {
        // Global Input Gain row (precedes the effect chain)
        u8g2.drawStr(0, 20, "GLOBAL  (before FX)");
        uint16_t g = g_inGainQ8;
        long whole = g / IN_GAIN_ONE;
        long frac  = (long)(g % IN_GAIN_ONE) * 100 / IN_GAIN_ONE;
        char gl[26];
        snprintf(gl, sizeof(gl), "Input Gain: %ld.%02ldx", whole, frac);
        u8g2.drawStr(0, 32, gl);
        drawBarGraph((int32_t)g, IN_GAIN_MIN, IN_GAIN_MAX, 35);
    } else {
        char effLine[26];
        snprintf(effLine, sizeof(effLine), "Pos %d/%d: %s",
                 slot + 1, CHAIN_LENGTH, chain.getEffectLongName(slot));
        u8g2.drawStr(0, 20, effLine);

        if (row == 0) {
            // Effect TYPE selector row
            char tLine[26];
            snprintf(tLine, sizeof(tLine), "Type: < %s >", chain.getEffectLongName(slot));
            u8g2.drawStr(0, 32, tLine);
        } else if ((uint8_t)(row - 1) < chain.getParamCount(slot)) {
            uint8_t pIdx = row - 1;
            char pLine[26];
            int32_t val = chain.getParam(slot, pIdx);
            snprintf(pLine, sizeof(pLine), "%s: %ld%s",
                     chain.getParamName(slot, pIdx), (long)val,
                     chain.getParamUnit(slot, pIdx));
            u8g2.drawStr(0, 32, pLine);

            drawBarGraph(val,
                         chain.getParamMin(slot, pIdx),
                         chain.getParamMax(slot, pIdx), 35);
        }
    }

    // Live input meter — set the Input Gain so this fills well on hard
    // strumming without pegging the far right (which means ADC clipping).
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(0, 49, "IN");
    int16_t pk = g_inPeak;
    if (pk < 0) pk = 0;
    uint8_t iw = (uint8_t)((uint32_t)pk * 104 / (ADC_PREC_VALUE / 2));
    if (iw > 104) iw = 104;
    u8g2.drawFrame(12, 44, 106, 7);
    if (iw > 0) u8g2.drawBox(13, 45, iw, 5);

    // Footer hints
    u8g2.drawStr(0, 57, "B1/B2:nav  B3:+  B4:-");
    u8g2.drawStr(0, 63, "Hold B2/3/4:save  B1:exit");
}

// ── Public API ────────────────────────────────────────────────────────────────

void displayUpdate(const AppState& s, EffectChain& chain) {
    u8g2.clearBuffer();
    if (s.editMode && s.activeSlot == 0)
        renderEdit(s, chain);
    else
        renderNormal(s, chain);
    u8g2.sendBuffer();
}

void displayShowSaved(uint8_t targetSlot) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_7x14B_tf);
    char msg[20];
    snprintf(msg, sizeof(msg), "Saved -> Slot %d", targetSlot + 1);
    uint8_t w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 36, msg);
    u8g2.sendBuffer();
    delay(700);
}
