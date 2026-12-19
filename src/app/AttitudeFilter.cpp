#include "AttitudeFilter.h"
#include "board_config.h"
#include <math.h>

static const float DEG2RAD = 0.017453292519943295f;
static const float RAD2DEG = 57.29577951308232f;

// Wraps an angle difference to [-180, 180].
static float wrap180(float a) {
  while (a > 180.0f) a -= 360.0f;
  while (a < -180.0f) a += 360.0f;
  return a;
}

// Wraps an angle to [0, 360).
static float wrap360(float a) {
  while (a >= 360.0f) a -= 360.0f;
  while (a < 0.0f) a += 360.0f;
  return a;
}

void AttitudeFilter::setMagOffset(float x, float y, float z) {
  _magOff[0] = x; _magOff[1] = y; _magOff[2] = z;
}

void AttitudeFilter::setZero(float roll_deg, float pitch_deg) {
  _zeroRoll = roll_deg;
  _zeroPitch = pitch_deg;
}

// Heading = atan2(-Yh, Xh) with the field projected on the horizontal plane (standard
// tilt compensation, aerospace convention). Uses the current roll/pitch of the filter.
float AttitudeFilter::headingFromMag(float mx, float my, float mz) const {
  const float phi = _roll * DEG2RAD, th = _pitch * DEG2RAD;
  const float sp = sinf(phi), cp = cosf(phi), st = sinf(th), ct = cosf(th);
  const float xh = mx * ct + my * sp * st + mz * cp * st;
  const float yh = my * cp - mz * sp;
  return wrap360(atan2f(-yh, xh) * RAD2DEG);
}

void AttitudeFilter::update(const ImuSample &s, const MagSample *mag) {
  const float accNorm = sqrtf(s.ax * s.ax + s.ay * s.ay + s.az * s.az);
  // The accelerometer only measures gravity when the box is not accelerating much.
  const bool accOk = fabsf(accNorm - 1.0f) <= ATT_ACC_GATE_G;
  const float accRoll = atan2f(-s.ay, -s.az) * RAD2DEG;
  const float accPitch = atan2f(s.ax, sqrtf(s.ay * s.ay + s.az * s.az)) * RAD2DEG;

  float dt = 0.0f;
  float yawStep = 0.0f;  // heading change from the gyro over dt, degrees
  _rateDps = sqrtf(s.gx * s.gx + s.gy * s.gy + s.gz * s.gz);

  if (!_rpInit) {
    if (!accOk) return;  // wait for a clean sample to start from
    _roll = accRoll;
    _pitch = accPitch;
    _rpInit = true;
  } else {
    dt = (float)(uint32_t)(s.t_us - _lastUs) * 1e-6f;
    if (dt <= 0.0f || dt > 0.1f) dt = 0.0f;  // gap or first sample: no integration

    // Euler angle rates from body rates (p = gx, q = gy, r = gz, deg/s).
    const float phi = _roll * DEG2RAD, th = _pitch * DEG2RAD;
    const float sp = sinf(phi), cp = cosf(phi);
    float ct = cosf(th);
    if (ct < 0.1f) ct = 0.1f;  // avoid the singularity at +-90 deg pitch
    const float tt = sinf(th) / ct;
    const float qr = s.gy * sp + s.gz * cp;
    _roll += (s.gx + qr * tt) * dt;
    _pitch += (s.gy * cp - s.gz * sp) * dt;
    yawStep = (qr / ct) * dt;

    if (accOk && dt > 0.0f) {
      const float k = dt / (ATT_TAU_S + dt);
      _roll += k * wrap180(accRoll - _roll);
      _pitch += k * (accPitch - _pitch);
    }
    _roll = wrap180(_roll);
    if (_pitch > 89.0f) _pitch = 89.0f;
    if (_pitch < -89.0f) _pitch = -89.0f;
  }
  _lastUs = s.t_us;
  _lastImuUs = s.t_us;

  // Heading: gyro integration, pulled towards the magnetometer heading.
  if (_hInit) _heading = wrap360(_heading + yawStep);
  if (mag && !mag->overflow) {
    const float hm = headingFromMag(mag->mx - _magOff[0], mag->my - _magOff[1], mag->mz - _magOff[2]);
    if (!_hInit) {
      _heading = hm;
      _hInit = true;
    } else if (dt > 0.0f) {
      const float k = dt / (ATT_HEADING_TAU_S + dt);
      _heading = wrap360(_heading + k * wrap180(hm - _heading));
    }
    _lastMagUs = s.t_us;
  }
}

AttitudeAngles AttitudeFilter::get(uint32_t nowUs) const {
  AttitudeAngles a;
  a.headingCalibrated = MAG_CALIBRATED;
  a.rollPitchValid = _rpInit && (uint32_t)(nowUs - _lastImuUs) <= ATT_STALE_US;
  if (a.rollPitchValid) {
    a.roll_deg = wrap180(_roll - _zeroRoll);
    a.pitch_deg = _pitch - _zeroPitch;
  }
  a.headingValid = a.rollPitchValid && _hInit && (uint32_t)(nowUs - _lastMagUs) <= ATT_MAG_STALE_US;
  if (a.headingValid) a.heading_deg = _heading;
  return a;
}

bool AttitudeFilter::captureZero(uint32_t nowUs, float &roll_deg, float &pitch_deg) {
  const bool fresh = _rpInit && (uint32_t)(nowUs - _lastImuUs) <= ATT_STALE_US;
  if (!fresh) return false;
  if (_rateDps > ATT_ZERO_MAX_RATE_DPS) return false;
  if (fabsf(_roll) > ATT_ZERO_MAX_DEG || fabsf(_pitch) > ATT_ZERO_MAX_DEG) return false;
  _zeroRoll = _roll;
  _zeroPitch = _pitch;
  roll_deg = _zeroRoll;
  pitch_deg = _zeroPitch;
  return true;
}
