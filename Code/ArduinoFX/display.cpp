#include "display.h"
#include "config.h"
#include <U8g2lib.h>
#include <Wire.h>

// SH1106 1.3" I2C — full frame buffer, hardware I2C on GP4/GP5
static U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);

static const char* const kSlotTabs[4] = { "FREE", "CLN", "RHY", "LED" };

void displayInit() {
    Wire.setSDA(PIN_SDA);
    Wire.setSCL(PIN_SCL);
    Wire.setClock(OLED_I2C_HZ);
    Wire.begin();
    u8g2.begin();
}

// ── Helpers ───────────────────────────────────────────────────────────────────

static void drawBarGraph(int32_t value, int32_t minV, int32_t maxV, uint8_t y) {
    int32_t range = maxV - minV;
    if (range <= 0) range = 1;
    uint8_t w = (uint8_t)((uint32_t)(value - minV) * 118 / (uint32_t)range);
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
        u8g2.drawStr(0, 48, "Hold BTN1 to edit");
    }
}

// ── Edit mode ─────────────────────────────────────────────────────────────────
static void renderEdit(const AppState& s, EffectChain& chain) {
    u8g2.setFont(u8g2_font_5x7_tf);

    // Title bar
    u8g2.drawStr(0, 7, "SLOT 1  [EDIT]");
    u8g2.drawHLine(0, 9, 128);

    // Find which absolute param index maps to (editEffectIdx, editParamIdx)
    char effLine[24];
    snprintf(effLine, sizeof(effLine), "Eff%d: %s",
             s.editEffectIdx + 1,
             chain.getEffectShortName(s.editEffectIdx));
    u8g2.drawStr(0, 20, effLine);

    uint8_t slot = s.editEffectIdx;
    uint8_t pIdx = s.editParamIdx;

    if (chain.getType(slot) == FX_NONE) {
        u8g2.drawStr(0, 32, "(no effect)");
    } else if (pIdx < chain.getParamCount(slot)) {
        // Parameter name + value
        char pLine[24];
        int32_t val = chain.getParam(slot, pIdx);
        snprintf(pLine, sizeof(pLine), "%s: %ld%s",
                 chain.getParamName(slot, pIdx), (long)val,
                 chain.getParamUnit(slot, pIdx));
        u8g2.drawStr(0, 32, pLine);

        // Bar graph
        drawBarGraph(val,
                     chain.getParamMin(slot, pIdx),
                     chain.getParamMax(slot, pIdx), 35);
    }

    // Footer hint
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(0, 56, "1/2:nav  3:+  4:-  2/3/4L:save");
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
