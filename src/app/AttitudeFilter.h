#pragma once
// Attitude computation (US-003): roll, pitch and magnetic heading from the IMU (accelerometer +
// gyro) and the magnetometer. Pure computation: no hardware access, depends only on types.h and
// board_config.h constants. Fed by main.cpp, read by Session (CSV) and Display (through main.cpp).
//
// Frame: body frame, X forward, Y starboard, Z down (right-handed). In this frame an accelerometer
// at rest and level reads (0, 0, -1) g. IMU_AXIS_MAP / MAG_AXIS_MAP must map the sensor axes to
// it: NOT validated on the board yet.
// Signs: roll > 0 = starboard down, pitch > 0 = bow up, heading 0..360 clockwise from magnetic north.
#include <stdint.h>
#include "common/types.h"

class AttitudeFilter {
public:
  // Sets the hard-iron offset (uT) subtracted from every magnetometer sample.
  void setMagOffset(float x, float y, float z);

  // Sets the roll/pitch zero offset (degrees), e.g. loaded from non-volatile storage.
  void setZero(float roll_deg, float pitch_deg);

  // Feeds one IMU sample (g, deg/s, body frame) and, if available and fresh, the latest
  // magnetometer sample (`mag` = nullptr otherwise). Call for every new IMU sample (~125 Hz).
  // Complementary filter: gyro integration corrected by the accelerometer (roll/pitch) and by
  // the tilt-compensated magnetometer (heading). Non-blocking, no dynamic allocation.
  void update(const ImuSample &s, const MagSample *mag);

  // Current angles with the zero offset applied. `nowUs` = micros(): angles are flagged invalid
  // when the IMU (or the magnetometer, for the heading) has not updated recently.
  AttitudeAngles get(uint32_t nowUs) const;

  // Stores the current roll/pitch as the new zero (box flat). Returns false if the attitude is
  // not valid, the box is moving, or the tilt is larger than ATT_ZERO_MAX_DEG (not flat).
  // On success the new offsets are returned in roll_deg / pitch_deg so the caller can persist them.
  bool captureZero(uint32_t nowUs, float &roll_deg, float &pitch_deg);

private:
  // Tilt-compensated magnetic heading (deg, 0..360) from a magnetometer vector in the body frame.
  float headingFromMag(float mx, float my, float mz) const;

  bool _rpInit = false, _hInit = false;
  float _roll = 0, _pitch = 0, _heading = 0;     // raw filter state, degrees (zero not applied)
  float _zeroRoll = 0, _zeroPitch = 0;
  float _magOff[3] = {0, 0, 0};
  float _rateDps = 0;                            // latest gyro norm, to refuse a zero while moving
  uint32_t _lastUs = 0, _lastImuUs = 0, _lastMagUs = 0;
};
