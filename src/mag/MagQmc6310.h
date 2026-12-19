#pragma once
// Magnetometer module: QMC6310 (3-axis), over I2C. Produces a MagSample (types.h).
// Knows nothing about the IMU, the GPS, the CSV or the display. It only measures the magnetic
// field; computing a heading (tilt compensation, fusion with the gyro) belongs to another module.
#include <Arduino.h>
#include <Wire.h>
#include "common/types.h"

class MagQmc6310 {
public:
  // Configures the sensor on the given bus (Wire, injected by main.cpp). Call once, after
  // PowerManager::begin() (the sensor rail must be on). Blocking only for a few I2C transfers.
  // Returns false if the chip does not answer (check the address with an I2C scan).
  bool begin(TwoWire &wire);

  // Reads one measurement if one is ready. Returns true and fills `out` (uT, body frame).
  // Non-blocking: returns false when no new data is available. Call at most every
  // MAG_PERIOD_US / 2 to limit traffic on the shared I2C bus.
  bool read(MagSample &out);

  bool isOnline() const { return _online; }

private:
  bool _online = false;
};
