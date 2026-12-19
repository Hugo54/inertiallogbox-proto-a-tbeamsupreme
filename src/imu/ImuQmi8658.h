#pragma once
// IMU module: QMI8658 (accelerometer + gyroscope), over SPI (CS = PIN_IMU_CS, bus shared with the microSD).
#include <Arduino.h>
#include <SPI.h>
#include "common/types.h"

class ImuQmi8658 {
public:
  // Configures the sensor on the injected SPI bus (already started by main.cpp, shared with the SD).
  // Blocking briefly (init); non-blocking afterwards.
  bool begin(SPIClass &spi);

  // Reads one sample if a measurement is ready. Returns true and fills `out`
  // (g, deg/s, body frame). Non-blocking.
  bool read(ImuSample &out);

  bool isOnline() const { return _online; }

private:
  bool _online = false;
};
