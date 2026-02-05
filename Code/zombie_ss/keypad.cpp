// keypad.cpp - Zombi SS 4x4 Matrix Keypad Driver

#include "keypad.h"

Keypad4x4 g_keypad;

const uint8_t Keypad4x4::rowPins[KP_ROWS] = {
    KP_ROW1_PIN, KP_ROW2_PIN, KP_ROW3_PIN, KP_ROW4_PIN
};

const uint8_t Keypad4x4::colPins[KP_COLS] = {
    KP_COL1_PIN, KP_COL2_PIN, KP_COL3_PIN, KP_COL4_PIN
};

// Key map: physical position -> KeyFunction
// Row-major order matching the 4x4 matrix
static const KeyFunction keyMap[KP_ROWS][KP_COLS] = {
    { KEY_FX1,  KEY_FX2,  KEY_FX3,    KEY_UP    },
    { KEY_FX4,  KEY_FX5,  KEY_FX6,    KEY_DOWN  },
    { KEY_SAVE, KEY_LOAD, KEY_TOGGLE,  KEY_ENTER },
    { KEY_BACK, KEY_PREV, KEY_NEXT,    KEY_MENU  }
};

void Keypad4x4::init() {
    // Configure row pins as outputs, initially HIGH (inactive)
    for (int r = 0; r < KP_ROWS; r++) {
        pinMode(rowPins[r], OUTPUT);
        digitalWrite(rowPins[r], HIGH);
    }
    // Configure column pins as inputs with pullup
    for (int c = 0; c < KP_COLS; c++) {
        pinMode(colPins[c], INPUT_PULLUP);
    }
    currentKey = KEY_NONE;
    lastKey = KEY_NONE;
    newPress = false;
}

KeyFunction Keypad4x4::scanMatrix() {
    for (int r = 0; r < KP_ROWS; r++) {
        // Drive one row LOW
        digitalWrite(rowPins[r], LOW);
        delayMicroseconds(10);  // Settling time

        for (int c = 0; c < KP_COLS; c++) {
            if (digitalRead(colPins[c]) == LOW) {
                // Key found at (r, c)
                digitalWrite(rowPins[r], HIGH);
                return keyMap[r][c];
            }
        }
        // Restore row HIGH
        digitalWrite(rowPins[r], HIGH);
    }
    return KEY_NONE;
}

bool Keypad4x4::scan() {
    uint32_t now = millis();
    if (now - lastScanTime < 5) return false;  // Scan every 5ms
    lastScanTime = now;

    KeyFunction raw = scanMatrix();

    // Debounce: key must be stable for KP_DEBOUNCE_MS
    if (raw != (KeyFunction)rawState) {
        rawState = (uint8_t)raw;
        debounceTimer = now;
    }

    if ((now - debounceTimer) >= KP_DEBOUNCE_MS) {
        KeyFunction debounced = (KeyFunction)rawState;
        if (debounced != currentKey) {
            lastKey = currentKey;
            currentKey = debounced;
            if (currentKey != KEY_NONE) {
                newPress = true;
                pressTime = now;
            }
            return true;  // State changed
        }
    }
    return false;
}

bool Keypad4x4::keyPressed(KeyFunction& key) {
    if (newPress) {
        key = currentKey;
        newPress = false;
        return true;
    }
    return false;
}

bool Keypad4x4::isHeld(KeyFunction key) const {
    return (currentKey == key);
}

uint32_t Keypad4x4::holdTime() const {
    if (currentKey == KEY_NONE) return 0;
    return millis() - pressTime;
}
