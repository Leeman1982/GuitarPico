// oled_ui.cpp - Zombi SS OLED UI Implementation
// SH1106 1.3" driver + full menu system with Zombi SS branding

#include "oled_ui.h"
#include "presets.h"
#include <cstring>

OledUI g_oled;

// ============================================================
// 5x7 Font Data (ASCII 32-126, 5 bytes per character)
// ============================================================
const uint8_t font5x7[] = {
    0x00,0x00,0x00,0x00,0x00, // space
    0x00,0x00,0x5F,0x00,0x00, // !
    0x00,0x07,0x00,0x07,0x00, // "
    0x14,0x7F,0x14,0x7F,0x14, // #
    0x24,0x2A,0x7F,0x2A,0x12, // $
    0x23,0x13,0x08,0x64,0x62, // %
    0x36,0x49,0x55,0x22,0x50, // &
    0x00,0x05,0x03,0x00,0x00, // '
    0x00,0x1C,0x22,0x41,0x00, // (
    0x00,0x41,0x22,0x1C,0x00, // )
    0x08,0x2A,0x1C,0x2A,0x08, // *
    0x08,0x08,0x3E,0x08,0x08, // +
    0x00,0x50,0x30,0x00,0x00, // ,
    0x08,0x08,0x08,0x08,0x08, // -
    0x00,0x60,0x60,0x00,0x00, // .
    0x20,0x10,0x08,0x04,0x02, // /
    0x3E,0x51,0x49,0x45,0x3E, // 0
    0x00,0x42,0x7F,0x40,0x00, // 1
    0x42,0x61,0x51,0x49,0x46, // 2
    0x21,0x41,0x45,0x4B,0x31, // 3
    0x18,0x14,0x12,0x7F,0x10, // 4
    0x27,0x45,0x45,0x45,0x39, // 5
    0x3C,0x4A,0x49,0x49,0x30, // 6
    0x01,0x71,0x09,0x05,0x03, // 7
    0x36,0x49,0x49,0x49,0x36, // 8
    0x06,0x49,0x49,0x29,0x1E, // 9
    0x00,0x36,0x36,0x00,0x00, // :
    0x00,0x56,0x36,0x00,0x00, // ;
    0x00,0x08,0x14,0x22,0x41, // <
    0x14,0x14,0x14,0x14,0x14, // =
    0x41,0x22,0x14,0x08,0x00, // >
    0x02,0x01,0x51,0x09,0x06, // ?
    0x32,0x49,0x79,0x41,0x3E, // @
    0x7E,0x11,0x11,0x11,0x7E, // A
    0x7F,0x49,0x49,0x49,0x36, // B
    0x3E,0x41,0x41,0x41,0x22, // C
    0x7F,0x41,0x41,0x22,0x1C, // D
    0x7F,0x49,0x49,0x49,0x41, // E
    0x7F,0x09,0x09,0x01,0x01, // F
    0x3E,0x41,0x41,0x51,0x32, // G
    0x7F,0x08,0x08,0x08,0x7F, // H
    0x00,0x41,0x7F,0x41,0x00, // I
    0x20,0x40,0x41,0x3F,0x01, // J
    0x7F,0x08,0x14,0x22,0x41, // K
    0x7F,0x40,0x40,0x40,0x40, // L
    0x7F,0x02,0x04,0x02,0x7F, // M
    0x7F,0x04,0x08,0x10,0x7F, // N
    0x3E,0x41,0x41,0x41,0x3E, // O
    0x7F,0x09,0x09,0x09,0x06, // P
    0x3E,0x41,0x51,0x21,0x5E, // Q
    0x7F,0x09,0x19,0x29,0x46, // R
    0x46,0x49,0x49,0x49,0x31, // S
    0x01,0x01,0x7F,0x01,0x01, // T
    0x3F,0x40,0x40,0x40,0x3F, // U
    0x1F,0x20,0x40,0x20,0x1F, // V
    0x7F,0x20,0x18,0x20,0x7F, // W
    0x63,0x14,0x08,0x14,0x63, // X
    0x03,0x04,0x78,0x04,0x03, // Y
    0x61,0x51,0x49,0x45,0x43, // Z
    0x00,0x00,0x7F,0x41,0x41, // [
    0x02,0x04,0x08,0x10,0x20, // backslash
    0x41,0x41,0x7F,0x00,0x00, // ]
    0x04,0x02,0x01,0x02,0x04, // ^
    0x40,0x40,0x40,0x40,0x40, // _
    0x00,0x01,0x02,0x04,0x00, // `
    0x20,0x54,0x54,0x54,0x78, // a
    0x7F,0x48,0x44,0x44,0x38, // b
    0x38,0x44,0x44,0x44,0x20, // c
    0x38,0x44,0x44,0x48,0x7F, // d
    0x38,0x54,0x54,0x54,0x18, // e
    0x08,0x7E,0x09,0x01,0x02, // f
    0x08,0x54,0x54,0x54,0x3C, // g
    0x7F,0x08,0x04,0x04,0x78, // h
    0x00,0x44,0x7D,0x40,0x00, // i
    0x20,0x40,0x44,0x3D,0x00, // j
    0x00,0x7F,0x10,0x28,0x44, // k
    0x00,0x41,0x7F,0x40,0x00, // l
    0x7C,0x04,0x18,0x04,0x78, // m
    0x7C,0x08,0x04,0x04,0x78, // n
    0x38,0x44,0x44,0x44,0x38, // o
    0x7C,0x14,0x14,0x14,0x08, // p
    0x08,0x14,0x14,0x18,0x7C, // q
    0x7C,0x08,0x04,0x04,0x08, // r
    0x48,0x54,0x54,0x54,0x20, // s
    0x04,0x3F,0x44,0x40,0x20, // t
    0x3C,0x40,0x40,0x20,0x7C, // u
    0x1C,0x20,0x40,0x20,0x1C, // v
    0x3C,0x40,0x30,0x40,0x3C, // w
    0x44,0x28,0x10,0x28,0x44, // x
    0x0C,0x50,0x50,0x50,0x3C, // y
    0x44,0x64,0x54,0x4C,0x44, // z
    0x00,0x08,0x36,0x41,0x00, // {
    0x00,0x00,0x7F,0x00,0x00, // |
    0x00,0x41,0x36,0x08,0x00, // }
    0x10,0x08,0x08,0x10,0x08, // ~
};

// ============================================================
// Zombi SS Logo Bitmap (32x16 pixels, compact skull-like icon)
// ============================================================
static const uint8_t zombiLogo[] = {
    // Row 0 (top 8 rows)
    0x00, 0x1C, 0x3E, 0x7F, // skull top
    0x7F, 0x77, 0x63, 0x77, // eye sockets
    0x7F, 0x7F, 0x3E, 0x1C, // skull top right
    0x00, 0x00, 0x00, 0x00, // padding
    // Row 1 (bottom 8 rows)
    0x00, 0x08, 0x1C, 0x3E, // jaw
    0x2A, 0x2A, 0x2A, 0x2A, // teeth
    0x3E, 0x1C, 0x08, 0x00, // jaw right
    0x00, 0x00, 0x00, 0x00, // padding
};

// ============================================================
// SH1106 Initialization
// ============================================================
void OledUI::init() {
    Wire.setSDA(OLED_SDA_PIN);
    Wire.setSCL(OLED_SCL_PIN);
    Wire.setClock(OLED_I2C_FREQ);
    Wire.begin();

    delay(100);  // SH1106 power-up delay

    // SH1106 init sequence
    sendCommand(SH1106_DISPLAYOFF);
    sendCommand(SH1106_SETDISPLAYCLOCKDIV);
    sendCommand(0x80);
    sendCommand(SH1106_SETMULTIPLEX);
    sendCommand(0x3F);  // 64 lines
    sendCommand(SH1106_SETDISPLAYOFFSET);
    sendCommand(0x00);
    sendCommand(SH1106_SETSTARTLINE | 0x00);
    sendCommand(SH1106_CHARGEPUMP);
    sendCommand(0x14);  // Enable charge pump
    sendCommand(SH1106_MEMORYMODE);
    sendCommand(0x00);
    sendCommand(SH1106_SEGREMAP | 0x01);  // Flip horizontally
    sendCommand(SH1106_COMSCANDEC);        // Flip vertically
    sendCommand(SH1106_SETCOMPINS);
    sendCommand(0x12);
    sendCommand(SH1106_SETCONTRAST);
    sendCommand(0xCF);
    sendCommand(SH1106_SETPRECHARGE);
    sendCommand(0xF1);
    sendCommand(SH1106_SETVCOMDETECT);
    sendCommand(0x40);
    sendCommand(SH1106_DISPLAYALLON_RES);
    sendCommand(SH1106_NORMALDISPLAY);
    sendCommand(SH1106_DISPLAYON);

    clear();
    splashTimer = millis();
    state = MENU_SPLASH;
}

void OledUI::sendCommand(uint8_t cmd) {
    Wire.beginTransmission(OLED_I2C_ADDR);
    Wire.write(0x00);  // Co=0, D/C=0 (command)
    Wire.write(cmd);
    Wire.endTransmission();
}

void OledUI::sendData(const uint8_t* data, size_t len) {
    // SH1106 requires page-by-page data transfer
    Wire.beginTransmission(OLED_I2C_ADDR);
    Wire.write(0x40);  // Co=0, D/C=1 (data)
    for (size_t i = 0; i < len && i < 16; i++) {
        Wire.write(data[i]);
    }
    Wire.endTransmission();
}

void OledUI::clear() {
    memset(buffer, 0, sizeof(buffer));
}

void OledUI::display() {
    for (int page = 0; page < 8; page++) {
        sendCommand(SH1106_SETPAGEADDR | page);
        sendCommand(SH1106_SETLOWCOLUMN | 0x02);   // SH1106 offset = 2
        sendCommand(SH1106_SETHIGHCOLUMN | 0x10);

        // Send page data in chunks (Wire buffer limit)
        uint8_t* pageData = &buffer[page * OLED_WIDTH];
        for (int col = 0; col < OLED_WIDTH; col += 16) {
            sendData(&pageData[col], 16);
        }
    }
}

// ============================================================
// Pixel Drawing
// ============================================================
void OledUI::drawPixel(int x, int y, bool on) {
    if (x < 0 || x >= OLED_WIDTH || y < 0 || y >= OLED_HEIGHT) return;
    if (on)
        buffer[x + (y / 8) * OLED_WIDTH] |= (1 << (y & 7));
    else
        buffer[x + (y / 8) * OLED_WIDTH] &= ~(1 << (y & 7));
}

void OledUI::drawHLine(int x, int y, int w) {
    for (int i = 0; i < w; i++) drawPixel(x + i, y, true);
}

void OledUI::drawVLine(int x, int y, int h) {
    for (int i = 0; i < h; i++) drawPixel(x, y + i, true);
}

void OledUI::drawRect(int x, int y, int w, int h) {
    drawHLine(x, y, w);
    drawHLine(x, y + h - 1, w);
    drawVLine(x, y, h);
    drawVLine(x + w - 1, y, h);
}

void OledUI::fillRect(int x, int y, int w, int h) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            drawPixel(x + i, y + j, true);
}

void OledUI::invertRegion(int x, int y, int w, int h) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int px = x + i, py = y + j;
            if (px >= 0 && px < OLED_WIDTH && py >= 0 && py < OLED_HEIGHT) {
                buffer[px + (py / 8) * OLED_WIDTH] ^= (1 << (py & 7));
            }
        }
}

void OledUI::drawProgressBar(int x, int y, int w, int h, int val, int maxVal) {
    drawRect(x, y, w, h);
    if (maxVal > 0) {
        int fill = (val * (w - 2)) / maxVal;
        if (fill > w - 2) fill = w - 2;
        fillRect(x + 1, y + 1, fill, h - 2);
    }
}

// ============================================================
// Text Drawing (5x7 font)
// ============================================================
void OledUI::drawChar5x7(int x, int y, char c) {
    if (c < 32 || c > 126) c = ' ';
    int idx = (c - 32) * 5;
    for (int col = 0; col < 5; col++) {
        uint8_t line = font5x7[idx + col];
        for (int row = 0; row < 7; row++) {
            if (line & (1 << row)) {
                drawPixel(x + col, y + row, true);
            }
        }
    }
}

void OledUI::setCursor(int x, int y) {
    cursorX = x;
    cursorY = y;
}

void OledUI::printChar(char c) {
    if (c == '\n') {
        cursorX = 0;
        cursorY += 9;
        return;
    }
    drawChar5x7(cursorX, cursorY, c);
    cursorX += 6;  // 5px char + 1px spacing
}

void OledUI::print(const char* str) {
    while (*str) {
        printChar(*str++);
    }
}

void OledUI::printCentered(const char* str, int y) {
    int len = strlen(str);
    int x = (OLED_WIDTH - len * 6) / 2;
    if (x < 0) x = 0;
    setCursor(x, y);
    print(str);
}

void OledUI::printNum(int32_t num) {
    char buf[12];
    snprintf(buf, sizeof(buf), "%ld", (long)num);
    print(buf);
}

// ============================================================
// Zombi SS Splash Screen
// ============================================================
void OledUI::drawSplash() {
    clear();

    // Draw border
    drawRect(0, 0, 128, 64);
    drawRect(2, 2, 124, 60);

    // Brand name - large centered text
    // "ZOMBI SS" in large block letters
    printCentered("= = = = = = = = =", 6);
    printCentered("Z O M B I  S S", 18);
    printCentered("= = = = = = = = =", 28);

    // Subtitle
    printCentered("GUITAR MULTI-FX", 40);
    printCentered("RP2350 // PCM5102", 50);

    display();
}

void OledUI::drawLogo(int x, int y) {
    // Draw a small skull-like logo icon
    for (int row = 0; row < 2; row++) {
        for (int col = 0; col < 12; col++) {
            uint8_t byte = zombiLogo[row * 16 + col];
            for (int bit = 0; bit < 8; bit++) {
                if (byte & (1 << bit)) {
                    drawPixel(x + col, y + row * 8 + bit, true);
                }
            }
        }
    }
}

// ============================================================
// Home Screen
// ============================================================
void OledUI::drawHome() {
    clear();

    // Header bar
    fillRect(0, 0, 128, 10);
    // Invert text on header
    setCursor(2, 1);
    // Draw "ZOMBI SS" inverted in header
    for (const char* p = "ZOMBI SS"; *p; p++) {
        drawChar5x7(cursorX, 1, *p);
        // Invert the character area
        for (int cx = cursorX; cx < cursorX + 5; cx++)
            for (int cy = 0; cy < 10; cy++)
                drawPixel(cx, cy, !((buffer[cx + (cy/8)*OLED_WIDTH] >> (cy&7)) & 1));
        cursorX += 6;
    }

    // Bypass indicator
    if (g_chain.bypassed) {
        setCursor(90, 1);
        print("BYP");
    }

    // Effect slots display
    drawEffectSlots();

    display();
}

void OledUI::drawEffectSlots() {
    int count = g_chain.getSlotCount();
    int yStart = 13;
    int lineH = 10;

    for (int i = 0; i < count && i < 5; i++) {  // Show max 5 slots on screen
        int idx = i + scrollOffset;
        if (idx >= count) break;

        int y = yStart + i * lineH;
        EffectBase* fx = g_chain.getSlot(idx);
        bool active = fx && fx->enabled;

        // Highlight selected slot
        if (idx == selectedSlot) {
            fillRect(0, y, 128, lineH);
        }

        // Slot number
        char slotNum[4];
        snprintf(slotNum, sizeof(slotNum), "%d:", idx + 1);
        setCursor(2, y + 1);
        if (idx == selectedSlot) {
            // Draw inverted
            for (const char* p = slotNum; *p; p++) {
                for (int cx = cursorX; cx < cursorX + 5; cx++)
                    for (int cy = y; cy < y + lineH; cy++)
                        drawPixel(cx, cy, false);
                drawChar5x7(cursorX, y + 1, *p);
                // Re-invert
                for (int cx = cursorX; cx < cursorX + 5; cx++)
                    for (int cy = y; cy < y + lineH; cy++) {
                        bool on = (buffer[cx + (cy/8)*OLED_WIDTH] >> (cy&7)) & 1;
                        drawPixel(cx, cy, !on);
                    }
                cursorX += 6;
            }
        } else {
            print(slotNum);
        }

        // Effect name
        const char* name = fx ? effectName(fx->type) : "Empty";
        setCursor(20, y + 1);
        if (idx == selectedSlot) {
            for (const char* p = name; *p; p++) {
                for (int cx = cursorX; cx < cursorX + 5; cx++)
                    for (int cy = y; cy < y + lineH; cy++)
                        drawPixel(cx, cy, false);
                drawChar5x7(cursorX, y + 1, *p);
                for (int cx = cursorX; cx < cursorX + 5; cx++)
                    for (int cy = y; cy < y + lineH; cy++) {
                        bool on = (buffer[cx + (cy/8)*OLED_WIDTH] >> (cy&7)) & 1;
                        drawPixel(cx, cy, !on);
                    }
                cursorX += 6;
            }
        } else {
            print(name);
        }

        // Active indicator
        if (active) {
            int bx = 110;
            if (idx == selectedSlot) {
                drawRect(bx, y + 1, 14, 8);
                setCursor(bx + 2, y + 1);
                // "ON" inverted
                for (const char* p = "ON"; *p; p++) {
                    for (int cx = cursorX; cx < cursorX + 5; cx++)
                        for (int cy = y; cy < y + lineH; cy++)
                            drawPixel(cx, cy, false);
                    drawChar5x7(cursorX, y + 1, *p);
                    for (int cx = cursorX; cx < cursorX + 5; cx++)
                        for (int cy = y; cy < y + lineH; cy++) {
                            bool on2 = (buffer[cx + (cy/8)*OLED_WIDTH] >> (cy&7)) & 1;
                            drawPixel(cx, cy, !on2);
                        }
                    cursorX += 6;
                }
            } else {
                fillRect(bx, y + 1, 14, 8);
                // Draw "ON" by clearing pixels (inverted)
                setCursor(bx + 2, y + 1);
                drawChar5x7(bx + 2, y + 1, 'O');
                drawChar5x7(bx + 8, y + 1, 'N');
                // Invert back
                for (int cx = bx; cx < bx + 14; cx++)
                    for (int cy = y + 1; cy < y + 9; cy++) {
                        bool on2 = (buffer[cx + (cy/8)*OLED_WIDTH] >> (cy&7)) & 1;
                        drawPixel(cx, cy, !on2);
                    }
            }
        }
    }

    // Bottom bar: hint
    drawHLine(0, 54, 128);
    setCursor(2, 56);
    switch (state) {
        case MENU_HOME:
            print("UP/DN:Sel ENT:Edit");
            break;
        case MENU_FX_SELECT:
            print("UP/DN:Type ENT:OK");
            break;
        case MENU_FX_PARAMS:
            print("UP/DN:Prm ENT:Adj");
            break;
        default:
            break;
    }
}

// ============================================================
// Effect Type Selection Screen
// ============================================================
void OledUI::drawFxSelect() {
    clear();

    // Header
    fillRect(0, 0, 128, 10);
    setCursor(2, 1);
    char hdr[24];
    snprintf(hdr, sizeof(hdr), "SLOT %d: SELECT FX", selectedSlot + 1);
    // Simple inverted header
    invertRegion(0, 0, 128, 10);
    print(hdr);
    invertRegion(0, 0, 128, 10);

    // List effect types
    int itemsVisible = 5;
    int listOffset = 0;
    if (selectedFxType >= itemsVisible) {
        listOffset = selectedFxType - itemsVisible + 1;
    }

    for (int i = 0; i < itemsVisible; i++) {
        int fxIdx = i + listOffset;
        if (fxIdx >= FX_TYPE_COUNT) break;

        int y = 13 + i * 10;
        if (fxIdx == selectedFxType) {
            fillRect(0, y, 128, 10);
            invertRegion(0, y, 128, 10);
        }
        setCursor(4, y + 1);
        print(effectName((EffectType)fxIdx));
        if (fxIdx == selectedFxType) {
            invertRegion(0, y, 128, 10);
        }
    }

    // Scroll indicator
    if (listOffset > 0) {
        setCursor(120, 13);
        printChar('^');
    }
    if (listOffset + itemsVisible < FX_TYPE_COUNT) {
        setCursor(120, 53);
        printChar('v');
    }

    drawHLine(0, 54, 128);
    setCursor(2, 56);
    print("BACK:Cancel ENT:OK");

    display();
}

// ============================================================
// Parameter Edit Screen
// ============================================================
void OledUI::drawFxParams() {
    clear();

    EffectBase* fx = g_chain.getSlot(selectedSlot);
    if (!fx) { state = MENU_HOME; return; }

    // Header
    fillRect(0, 0, 128, 10);
    invertRegion(0, 0, 128, 10);
    setCursor(2, 1);
    char hdr[24];
    snprintf(hdr, sizeof(hdr), "%d:%s", selectedSlot + 1, effectName(fx->type));
    print(hdr);
    // Enabled indicator
    setCursor(100, 1);
    print(fx->enabled ? "[ON]" : "[--]");
    invertRegion(0, 0, 128, 10);

    int paramCount = fx->getParamCount();
    const ParamDef* defs = fx->getParamDefs();
    if (!defs || paramCount == 0) {
        setCursor(10, 30);
        print("No parameters");
        display();
        return;
    }

    int itemsVisible = 4;
    int listOffset = 0;
    if (selectedParam >= itemsVisible) {
        listOffset = selectedParam - itemsVisible + 1;
    }

    for (int i = 0; i < itemsVisible; i++) {
        int pIdx = i + listOffset;
        if (pIdx >= paramCount) break;

        int y = 13 + i * 12;
        if (pIdx == selectedParam) {
            fillRect(0, y, 128, 12);
            invertRegion(0, y, 128, 12);
        }

        // Param name
        setCursor(2, y + 2);
        print(defs[pIdx].name);

        // Param value with bar
        int32_t val = fx->getParam(pIdx);
        int32_t mn = defs[pIdx].minVal;
        int32_t mx = defs[pIdx].maxVal;

        // Value number
        char vbuf[10];
        snprintf(vbuf, sizeof(vbuf), "%ld", (long)val);
        setCursor(70, y + 2);
        print(vbuf);

        // Mini progress bar
        if (mx > mn) {
            int barW = 28;
            int barX = 98;
            int fill = ((val - mn) * barW) / (mx - mn);
            drawRect(barX, y + 2, barW, 7);
            fillRect(barX + 1, y + 3, fill, 5);
        }

        if (pIdx == selectedParam) {
            invertRegion(0, y, 128, 12);
        }
    }

    drawHLine(0, 54, 128);
    setCursor(2, 56);
    if (editing) {
        print("UP/DN:Value BCK:Done");
    } else {
        print("TOG:On/Off ENT:Edit");
    }

    display();
}

// ============================================================
// Preset Save/Load Screens
// ============================================================
void OledUI::drawPresetSave() {
    clear();
    fillRect(0, 0, 128, 10);
    invertRegion(0, 0, 128, 10);
    setCursor(2, 1);
    print("SAVE PRESET");
    invertRegion(0, 0, 128, 10);

    for (int i = 0; i < MAX_PRESETS && i < 5; i++) {
        int idx = i + scrollOffset;
        if (idx >= MAX_PRESETS) break;
        int y = 13 + i * 10;

        if (idx == selectedPreset) {
            fillRect(0, y, 128, 10);
            invertRegion(0, y, 128, 10);
        }

        char line[24];
        Preset p;
        bool valid = g_presets.load(idx, p);
        if (valid) {
            snprintf(line, sizeof(line), "%d: %s", idx + 1, p.name);
        } else {
            snprintf(line, sizeof(line), "%d: [Empty]", idx + 1);
        }
        setCursor(4, y + 1);
        print(line);

        if (idx == selectedPreset) {
            invertRegion(0, y, 128, 10);
        }
    }

    drawHLine(0, 54, 128);
    setCursor(2, 56);
    print("ENT:Save BCK:Cancel");
    display();
}

void OledUI::drawPresetLoad() {
    clear();
    fillRect(0, 0, 128, 10);
    invertRegion(0, 0, 128, 10);
    setCursor(2, 1);
    print("LOAD PRESET");
    invertRegion(0, 0, 128, 10);

    for (int i = 0; i < MAX_PRESETS && i < 5; i++) {
        int idx = i + scrollOffset;
        if (idx >= MAX_PRESETS) break;
        int y = 13 + i * 10;

        if (idx == selectedPreset) {
            fillRect(0, y, 128, 10);
            invertRegion(0, y, 128, 10);
        }

        char line[24];
        Preset p;
        bool valid = g_presets.load(idx, p);
        if (valid) {
            snprintf(line, sizeof(line), "%d: %s", idx + 1, p.name);
        } else {
            snprintf(line, sizeof(line), "%d: [Empty]", idx + 1);
        }
        setCursor(4, y + 1);
        print(line);

        if (idx == selectedPreset) {
            invertRegion(0, y, 128, 10);
        }
    }

    drawHLine(0, 54, 128);
    setCursor(2, 56);
    print("ENT:Load BCK:Cancel");
    display();
}

void OledUI::drawPresetNameEdit() {
    clear();
    fillRect(0, 0, 128, 10);
    invertRegion(0, 0, 128, 10);
    setCursor(2, 1);
    print("PRESET NAME");
    invertRegion(0, 0, 128, 10);

    // Draw name with cursor
    int nameX = 10;
    int nameY = 25;
    drawRect(nameX - 2, nameY - 2, PRESET_NAME_LEN * 8 + 4, 14);

    for (int i = 0; i < PRESET_NAME_LEN; i++) {
        char c = presetName[i];
        if (c == 0) c = '_';
        setCursor(nameX + i * 8, nameY);
        printChar(c);
        if (i == nameEditPos) {
            // Underline cursor
            drawHLine(nameX + i * 8, nameY + 8, 6);
            drawHLine(nameX + i * 8, nameY + 9, 6);
        }
    }

    drawHLine(0, 54, 128);
    setCursor(2, 56);
    print("UP/DN:Char NXT:Move");
    display();
}

// ============================================================
// Level Meter
// ============================================================
void OledUI::drawLevelMeter(int16_t level) {
    int barH = 4;
    int y = 63 - barH;
    int absLevel = abs(level);
    int barW = (absLevel * 126) / 32768;
    if (barW > 126) barW = 126;
    fillRect(1, y, barW, barH);
}

// ============================================================
// About Screen
// ============================================================
void OledUI::drawAbout() {
    clear();
    drawRect(0, 0, 128, 64);

    printCentered("ZOMBI SS", 6);
    printCentered("Guitar Multi-FX", 18);
    drawHLine(10, 28, 108);
    printCentered("RP2350 Dual Core", 32);
    printCentered("PCM5102 24bit DAC", 42);
    printCentered("v1.0", 52);

    display();
}

// ============================================================
// Menu Input Handler
// ============================================================
void OledUI::update(KeyFunction key) {
    // Handle splash timeout
    if (state == MENU_SPLASH) {
        if (millis() - splashTimer > 2000 || key != KEY_NONE) {
            state = MENU_HOME;
            drawHome();
        }
        return;
    }

    if (key == KEY_NONE) return;

    switch (state) {
    // ---- HOME SCREEN ----
    case MENU_HOME:
        switch (key) {
        case KEY_UP:
            if (selectedSlot > 0) selectedSlot--;
            if (selectedSlot < scrollOffset) scrollOffset = selectedSlot;
            drawHome();
            break;
        case KEY_DOWN:
            if (selectedSlot < g_chain.getSlotCount() - 1) selectedSlot++;
            if (selectedSlot >= scrollOffset + 5) scrollOffset = selectedSlot - 4;
            drawHome();
            break;
        case KEY_ENTER:
            selectedParam = 0;
            editing = false;
            state = MENU_FX_PARAMS;
            drawFxParams();
            break;
        case KEY_MENU:
            selectedFxType = (int)g_chain.getSlotType(selectedSlot);
            state = MENU_FX_SELECT;
            drawFxSelect();
            break;
        case KEY_TOGGLE:
            g_chain.setSlotEnabled(selectedSlot, !g_chain.getSlotEnabled(selectedSlot));
            drawHome();
            break;
        case KEY_SAVE:
            selectedPreset = 0;
            scrollOffset = 0;
            state = MENU_PRESET_SAVE;
            drawPresetSave();
            break;
        case KEY_LOAD:
            selectedPreset = 0;
            scrollOffset = 0;
            state = MENU_PRESET_LOAD;
            drawPresetLoad();
            break;
        case KEY_FX1: case KEY_FX2: case KEY_FX3:
        case KEY_FX4: case KEY_FX5: case KEY_FX6: {
            int slot = (key <= KEY_FX3) ? (key - KEY_FX1) : (key - KEY_FX4 + 3);
            if (slot < g_chain.getSlotCount()) {
                g_chain.setSlotEnabled(slot, !g_chain.getSlotEnabled(slot));
            }
            drawHome();
            break;
        }
        case KEY_BACK:
            g_chain.bypassed = !g_chain.bypassed;
            drawHome();
            break;
        default:
            break;
        }
        break;

    // ---- FX TYPE SELECTION ----
    case MENU_FX_SELECT:
        switch (key) {
        case KEY_UP:
            if (selectedFxType > 0) selectedFxType--;
            drawFxSelect();
            break;
        case KEY_DOWN:
            if (selectedFxType < FX_TYPE_COUNT - 1) selectedFxType++;
            drawFxSelect();
            break;
        case KEY_ENTER:
            g_chain.setSlotType(selectedSlot, (EffectType)selectedFxType);
            state = MENU_HOME;
            drawHome();
            break;
        case KEY_BACK:
            state = MENU_HOME;
            drawHome();
            break;
        default:
            break;
        }
        break;

    // ---- PARAMETER EDITING ----
    case MENU_FX_PARAMS: {
        EffectBase* fx = g_chain.getSlot(selectedSlot);
        if (!fx) { state = MENU_HOME; drawHome(); break; }
        int pc = fx->getParamCount();
        const ParamDef* defs = fx->getParamDefs();

        switch (key) {
        case KEY_UP:
            if (editing && defs) {
                int32_t val = fx->getParam(selectedParam);
                int32_t step = (defs[selectedParam].maxVal - defs[selectedParam].minVal) / 50;
                if (step < 1) step = 1;
                val += step;
                if (val > defs[selectedParam].maxVal) val = defs[selectedParam].maxVal;
                fx->setParam(selectedParam, val);
            } else {
                if (selectedParam > 0) selectedParam--;
            }
            drawFxParams();
            break;
        case KEY_DOWN:
            if (editing && defs) {
                int32_t val = fx->getParam(selectedParam);
                int32_t step = (defs[selectedParam].maxVal - defs[selectedParam].minVal) / 50;
                if (step < 1) step = 1;
                val -= step;
                if (val < defs[selectedParam].minVal) val = defs[selectedParam].minVal;
                fx->setParam(selectedParam, val);
            } else {
                if (selectedParam < pc - 1) selectedParam++;
            }
            drawFxParams();
            break;
        case KEY_ENTER:
            editing = !editing;
            drawFxParams();
            break;
        case KEY_TOGGLE:
            fx->enabled = !fx->enabled;
            drawFxParams();
            break;
        case KEY_BACK:
            editing = false;
            state = MENU_HOME;
            drawHome();
            break;
        case KEY_NEXT:
            if (editing && defs) {
                int32_t val = fx->getParam(selectedParam);
                val++;
                if (val > defs[selectedParam].maxVal) val = defs[selectedParam].maxVal;
                fx->setParam(selectedParam, val);
                drawFxParams();
            }
            break;
        case KEY_PREV:
            if (editing && defs) {
                int32_t val = fx->getParam(selectedParam);
                val--;
                if (val < defs[selectedParam].minVal) val = defs[selectedParam].minVal;
                fx->setParam(selectedParam, val);
                drawFxParams();
            }
            break;
        default:
            break;
        }
        break;
    }

    // ---- PRESET SAVE ----
    case MENU_PRESET_SAVE:
        switch (key) {
        case KEY_UP:
            if (selectedPreset > 0) selectedPreset--;
            if (selectedPreset < scrollOffset) scrollOffset = selectedPreset;
            drawPresetSave();
            break;
        case KEY_DOWN:
            if (selectedPreset < MAX_PRESETS - 1) selectedPreset++;
            if (selectedPreset >= scrollOffset + 5) scrollOffset = selectedPreset - 4;
            drawPresetSave();
            break;
        case KEY_ENTER:
            // Enter name edit mode
            memset(presetName, 0, PRESET_NAME_LEN);
            snprintf(presetName, PRESET_NAME_LEN, "PRESET %d", selectedPreset + 1);
            nameEditPos = 0;
            state = MENU_PRESET_NAME;
            drawPresetNameEdit();
            break;
        case KEY_BACK:
            state = MENU_HOME;
            drawHome();
            break;
        default:
            break;
        }
        break;

    // ---- PRESET LOAD ----
    case MENU_PRESET_LOAD:
        switch (key) {
        case KEY_UP:
            if (selectedPreset > 0) selectedPreset--;
            if (selectedPreset < scrollOffset) scrollOffset = selectedPreset;
            drawPresetLoad();
            break;
        case KEY_DOWN:
            if (selectedPreset < MAX_PRESETS - 1) selectedPreset++;
            if (selectedPreset >= scrollOffset + 5) scrollOffset = selectedPreset - 4;
            drawPresetLoad();
            break;
        case KEY_ENTER: {
            Preset p;
            if (g_presets.load(selectedPreset, p)) {
                g_chain.loadFromPreset(p);
            }
            state = MENU_HOME;
            selectedSlot = 0;
            scrollOffset = 0;
            drawHome();
            break;
        }
        case KEY_BACK:
            state = MENU_HOME;
            drawHome();
            break;
        default:
            break;
        }
        break;

    // ---- PRESET NAME EDIT ----
    case MENU_PRESET_NAME:
        switch (key) {
        case KEY_UP: {
            char c = presetName[nameEditPos];
            if (c == 0) c = 'A';
            else if (c == 'Z') c = 'a';
            else if (c == 'z') c = '0';
            else if (c == '9') c = ' ';
            else if (c == ' ') c = 'A';
            else c++;
            presetName[nameEditPos] = c;
            drawPresetNameEdit();
            break;
        }
        case KEY_DOWN: {
            char c = presetName[nameEditPos];
            if (c == 0 || c == 'A') c = ' ';
            else if (c == ' ') c = '9';
            else if (c == '0') c = 'z';
            else if (c == 'a') c = 'Z';
            else c--;
            presetName[nameEditPos] = c;
            drawPresetNameEdit();
            break;
        }
        case KEY_NEXT:
            if (nameEditPos < PRESET_NAME_LEN - 2) nameEditPos++;
            drawPresetNameEdit();
            break;
        case KEY_PREV:
            if (nameEditPos > 0) nameEditPos--;
            drawPresetNameEdit();
            break;
        case KEY_ENTER: {
            // Save preset
            Preset p;
            g_chain.saveToPreset(p);
            strncpy(p.name, presetName, PRESET_NAME_LEN - 1);
            p.name[PRESET_NAME_LEN - 1] = '\0';
            g_presets.save(selectedPreset, p);
            state = MENU_HOME;
            drawHome();
            break;
        }
        case KEY_BACK:
            state = MENU_PRESET_SAVE;
            drawPresetSave();
            break;
        default:
            break;
        }
        break;

    case MENU_ABOUT:
        if (key == KEY_BACK || key == KEY_MENU) {
            state = MENU_HOME;
            drawHome();
        }
        break;

    default:
        break;
    }
}
