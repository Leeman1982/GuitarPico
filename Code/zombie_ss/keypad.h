// keypad.h - Zombi SS 4x4 Matrix Keypad Driver
// Scans the 4x4 matrix keypad with debouncing

#ifndef ZOMBI_KEYPAD_H
#define ZOMBI_KEYPAD_H

#include <Arduino.h>
#include "config.h"

class Keypad4x4 {
public:
    void init();

    // Call from loop to scan keys. Returns true if state changed.
    bool scan();

    // Get currently pressed key (KEY_NONE if nothing pressed)
    KeyFunction getKey() const { return currentKey; }

    // Check for new press event (edge-triggered, auto-clears)
    bool keyPressed(KeyFunction& key);

    // Check if a specific key is held
    bool isHeld(KeyFunction key) const;

    // Milliseconds the current key has been held
    uint32_t holdTime() const;

private:
    static const uint8_t rowPins[KP_ROWS];
    static const uint8_t colPins[KP_COLS];

    KeyFunction currentKey = KEY_NONE;
    KeyFunction lastKey = KEY_NONE;
    bool        newPress = false;
    uint32_t    pressTime = 0;
    uint32_t    lastScanTime = 0;

    // Debounce state
    uint8_t     rawState = 0xFF;
    uint8_t     debouncedState = 0xFF;
    uint32_t    debounceTimer = 0;

    KeyFunction scanMatrix();
};

extern Keypad4x4 g_keypad;

#endif // ZOMBI_KEYPAD_H
