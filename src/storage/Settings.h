#pragma once
// Non-volatile settings (ESP32 NVS through Preferences). Stores the roll/pitch zero offsets so
// they survive a power cycle (US-003, REQ-ATT-08). Knows nothing about the sensors or the CSV.
#include <Arduino.h>

class Settings {
public:
  // Opens the storage namespace. Returns false on failure (logged). Call once in setup().
  bool begin();

  // Loads the roll/pitch zero offsets (degrees). Returns false if none was saved yet
  // (outputs untouched).
  bool loadZero(float &roll_deg, float &pitch_deg);

  // Saves the roll/pitch zero offsets (degrees). Writes to flash: call only on user action,
  // never in a recording path. Returns false on failure.
  bool saveZero(float roll_deg, float pitch_deg);

  bool isOnline() const { return _online; }

private:
  bool _online = false;
};
