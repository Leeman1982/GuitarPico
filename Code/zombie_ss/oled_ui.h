// oled_ui.h - Zombi SS OLED UI (SH1106 1.3" 128x64)
// Display driver and menu system with Zombi SS branding

#ifndef ZOMBI_OLED_UI_H
#define ZOMBI_OLED_UI_H

#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "dsp_effects.h"
#include "effect_chain.h"

// ============================================================
// SH1106 OLED Commands
// ============================================================
#define SH1106_SETCONTRAST       0x81
#define SH1106_DISPLAYALLON_RES  0xA4
#define SH1106_NORMALDISPLAY     0xA6
#define SH1106_INVERTDISPLAY     0xA7
#define SH1106_DISPLAYOFF        0xAE
#define SH1106_DISPLAYON         0xAF
#define SH1106_SETDISPLAYOFFSET  0xD3
#define SH1106_SETCOMPINS        0xDA
#define SH1106_SETVCOMDETECT     0xDB
#define SH1106_SETDISPLAYCLOCKDIV 0xD5
#define SH1106_SETPRECHARGE      0xD9
#define SH1106_SETMULTIPLEX      0xA8
#define SH1106_SETLOWCOLUMN      0x00
#define SH1106_SETHIGHCOLUMN     0x10
#define SH1106_SETSTARTLINE      0x40
#define SH1106_MEMORYMODE        0x20
#define SH1106_SEGREMAP          0xA0
#define SH1106_COMSCANDEC        0xC8
#define SH1106_COMSCANINC        0xC0
#define SH1106_CHARGEPUMP        0x8D
#define SH1106_SETPAGEADDR       0xB0

// ============================================================
// Menu States
// ============================================================
enum MenuState {
    MENU_SPLASH,        // Boot splash screen
    MENU_HOME,          // Main home: show active effects
    MENU_FX_SELECT,     // Select effect type for a slot
    MENU_FX_PARAMS,     // Edit effect parameters
    MENU_PRESET_SAVE,   // Save preset
    MENU_PRESET_LOAD,   // Load preset
    MENU_PRESET_NAME,   // Edit preset name
    MENU_TUNER,         // Guitar tuner display
    MENU_ABOUT          // About / version
};

// ============================================================
// OLED Display Class
// ============================================================
class OledUI {
public:
    void init();
    void clear();
    void display();

    // Text drawing
    void setCursor(int x, int y);
    void print(const char* str);
    void printCentered(const char* str, int y);
    void printNum(int32_t num);
    void printChar(char c);

    // Graphics
    void drawHLine(int x, int y, int w);
    void drawVLine(int x, int y, int h);
    void drawRect(int x, int y, int w, int h);
    void fillRect(int x, int y, int w, int h);
    void drawPixel(int x, int y, bool on = true);
    void drawProgressBar(int x, int y, int w, int h, int val, int maxVal);
    void invertRegion(int x, int y, int w, int h);

    // Branding
    void drawSplash();
    void drawLogo(int x, int y);

    // Menu system
    void update(KeyFunction key);  // Call from UI loop
    MenuState getState() const { return state; }

    // Home screen
    void drawHome();
    void drawEffectSlots();

    // Effect selection screen
    void drawFxSelect();

    // Parameter editing screen
    void drawFxParams();

    // Preset screens
    void drawPresetSave();
    void drawPresetLoad();
    void drawPresetNameEdit();

    // Signal level meter
    void drawLevelMeter(int16_t level);

    // About screen
    void drawAbout();

private:
    uint8_t buffer[OLED_WIDTH * OLED_HEIGHT / 8];
    int cursorX = 0, cursorY = 0;
    MenuState state = MENU_SPLASH;

    // Menu navigation state
    int selectedSlot = 0;
    int selectedFxType = 0;
    int selectedParam = 0;
    int selectedPreset = 0;
    int scrollOffset = 0;
    int nameEditPos = 0;
    char presetName[PRESET_NAME_LEN];
    uint32_t splashTimer = 0;
    bool editing = false;

    // Internal
    void sendCommand(uint8_t cmd);
    void sendData(const uint8_t* data, size_t len);
    void drawChar5x7(int x, int y, char c);
};

extern OledUI g_oled;

// 5x7 Font (ASCII 32-126) - compact bitmap font
extern const uint8_t font5x7[];

#endif // ZOMBI_OLED_UI_H
