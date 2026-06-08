#pragma once
#include <Arduino.h>

enum BtnState : uint8_t { BTN_IDLE, BTN_DEBOUNCE, BTN_HELD, BTN_LP_FIRED };

class Button {
public:
    Button() : _pin(0), _state(BTN_IDLE), _pressedAt(0),
               _shortFired(false), _longFired(false) {}
    explicit Button(uint8_t pin) : _pin(pin), _state(BTN_IDLE), _pressedAt(0),
                                   _shortFired(false), _longFired(false) {}

    void begin(uint8_t pin) {
        _pin = pin;
        pinMode(_pin, INPUT_PULLUP);
    }

    void update() {
        bool pressed = (digitalRead(_pin) == LOW);
        uint32_t now = millis();

        switch (_state) {
            case BTN_IDLE:
                if (pressed) { _state = BTN_DEBOUNCE; _pressedAt = now; }
                break;
            case BTN_DEBOUNCE:
                if (!pressed) { _state = BTN_IDLE; }
                else if (now - _pressedAt >= 20) { _state = BTN_HELD; }
                break;
            case BTN_HELD:
                if (!pressed) {
                    if (!_longFired) _shortFired = true;
                    _state = BTN_IDLE; _longFired = false;
                } else if (now - _pressedAt >= 700 && !_longFired) {
                    _longFired = true;
                    _state = BTN_LP_FIRED;
                }
                break;
            case BTN_LP_FIRED:
                if (!pressed) { _state = BTN_IDLE; _longFired = false; }
                break;
        }
    }

    bool shortPress() {
        if (_shortFired) { _shortFired = false; return true; }
        return false;
    }
    bool longPress() {
        if (_longFired && _state == BTN_LP_FIRED) { _longFired = false; return true; }
        return false;
    }

private:
    uint8_t  _pin;
    BtnState _state;
    uint32_t _pressedAt;
    bool     _shortFired;
    bool     _longFired;
};

extern Button btn[4];
