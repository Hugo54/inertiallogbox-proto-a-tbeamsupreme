#include "Button.h"
#include "board_config.h"

void Button::begin(int pin) {
  _pin = pin;
  pinMode(_pin, INPUT_PULLUP);
  _lastRaw = _stable = digitalRead(_pin);
  _longFired = (_stable == LOW);  // held at power-up: ignore until released
}

ButtonEvent Button::poll(uint32_t nowMs) {
  const bool raw = digitalRead(_pin);
  if (raw != _lastRaw) { _lastRaw = raw; _changeMs = nowMs; }
  if (raw != _stable && (uint32_t)(nowMs - _changeMs) >= BUTTON_DEBOUNCE_MS) {
    _stable = raw;
    if (_stable == LOW) {
      _pressMs = nowMs;
      _longFired = false;
    } else if (!_longFired) {
      return ButtonEvent::Short;  // released before the long-press delay
    }
  }
  if (_stable == LOW && !_longFired && (uint32_t)(nowMs - _pressMs) >= BUTTON_LONG_MS) {
    _longFired = true;
    return ButtonEvent::Long;
  }
  return ButtonEvent::None;
}
