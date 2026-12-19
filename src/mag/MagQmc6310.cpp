#include "MagQmc6310.h"
#include "board_config.h"
#include <MagnetometerDrv.hpp>

static const char *TAG = "MAG";
static SensorQMC6310 s_mag;

// Initialises the QMC6310 in continuous mode at MAG_ODR_HZ, +/-8 gauss range.
// Failure is logged and leaves the module offline; the other components keep working.
bool MagQmc6310::begin(TwoWire &wire) {
  _online = s_mag.begin(wire, ADDR_QMC6310, PIN_I2C_SENSOR_SDA, PIN_I2C_SENSOR_SCL);
  if (!_online) {
    LOGE(TAG, "QMC6310 not found on I2C (0x%02X). Run an I2C scan (0x1C expected).", ADDR_QMC6310);
    return false;
  }
  if (!s_mag.configMagnetometer(OperationMode::CONTINUOUS_MEASUREMENT, MagFullScaleRange::FS_8G,
                                MAG_ODR_HZ, MagOverSampleRatio::OSR_1, MagDownSampleRatio::DSR_1)) {
    LOGE(TAG, "QMC6310 configuration failed");
    _online = false;
    return false;
  }
  LOGI(TAG, "QMC6310 ready at %d Hz", (int)MAG_ODR_HZ);
  return true;
}

// Reads the field in gauss from the library, converts to microtesla (1 G = 100 uT), then maps
// the sensor axes to the body frame (X forward, Y starboard, Z down) with MAG_AXIS_MAP.
// The sensor-to-boat mapping and the hard/soft-iron calibration are NOT validated yet.
bool MagQmc6310::read(MagSample &out) {
  if (!_online) return false;
  MagnetometerData d;
  if (!s_mag.readData(d)) return false;

  const float g[3] = {d.magnetic_field.x, d.magnetic_field.y, d.magnetic_field.z};
  float b[3];
  for (int i = 0; i < 3; i++) b[i] = g[MAG_AXIS_MAP[i][0]] * MAG_AXIS_MAP[i][1] * 100.0f;

  out.t_us = micros();
  out.mx = b[0]; out.my = b[1]; out.mz = b[2];
  out.overflow = d.overflow;
  return true;
}
