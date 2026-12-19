#pragma once
// Button module: debounced short press and long press, non-blocking.
#include <Arduino.h>

enum class ButtonEvent { None, Short, Long };

class Button {
public:
  // Configures the pin as input with pull-up (active-low button).
  void begin(int pin);

  // Call on every loop() iteration. Returns:
  //  - Short: once, when the button is RELEASED after a press shorter than BUTTON_LONG_MS;
  //  - Long : once, as soon as the press reaches BUTTON_LONG_MS (button still held);
  //  - None : otherwise. A press already held at power-up produces no event.
  ButtonEvent poll(uint32_t nowMs);

private:
  int _pin = -1;
  bool _lastRaw = true;
  bool _stable = true;
  bool _longFired = false;
  uint32_t _changeMs = 0;
  uint32_t _pressMs = 0;
};
