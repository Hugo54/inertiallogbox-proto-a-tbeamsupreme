#pragma once
// Structures de données partagées. Aucune dépendance matérielle.
// Unités : g, °/s, m/s, degrés décimaux, mètres.
#include <stdint.h>

struct ImuSample {
  uint32_t t_us = 0;                 // micros() à la lecture
  float ax = 0, ay = 0, az = 0;      // g
  float gx = 0, gy = 0, gz = 0;      // °/s
};

struct MagSample {
  uint32_t t_us = 0;                 // micros() at read time
  float mx = 0, my = 0, mz = 0;      // uT, body frame (X forward, Y starboard, Z down), uncalibrated
  bool overflow = false;             // sensor saturated: values unreliable
};

// Attitude computed by app/AttitudeFilter (degrees). Validity flags: false = do not use.
struct AttitudeAngles {
  bool rollPitchValid = false;
  bool headingValid = false;
  bool headingCalibrated = false;    // false until the magnetometer is calibrated (board_config.h)
  float roll_deg = 0;                // > 0 = starboard down, zero offset applied
  float pitch_deg = 0;               // > 0 = bow up, zero offset applied
  float heading_deg = 0;             // 0..360, clockwise, 0 = magnetic north
};

struct GpsFix {
  bool     valid = false;            // position valide
  uint32_t t_ms = 0;                 // millis() à la réception
  uint16_t year = 0;
  uint8_t  month = 0, day = 0, hour = 0, minute = 0, second = 0, centisecond = 0;
  double   lat = 0, lon = 0;         // degrés décimaux
  float    alt_m = 0;
  float    speed_ms = 0;
  float    course_deg = 0;
  uint8_t  sats = 0;
  float    hdop = 0;
  uint32_t age_ms = 0;               // âge de la position au moment de la lecture
};

struct PowerStatus {
  uint16_t vbat_mv = 0;
  int8_t   percent = -1;             // -1 = inconnu
  bool     charging = false;
  bool     vbus = false;
};

// Informations à afficher (le module Display ne lit aucun capteur).
struct DisplayInfo {
  bool recording = false;
  bool gpsOnline = false, imuOnline = false, sdOnline = false;
  uint8_t sats = 0;
  bool gpsFix = false;
  float speed_kn = 0;
  int8_t batteryPercent = -1;
  bool charging = false;
  uint32_t elapsed_s = 0;
  uint32_t rows = 0;                 // CSV rows written in the current session
  bool magEnabled = false;           // false = magnetometer disabled in board_config.h
  bool magOnline = false;
  bool posValid = false;             // lat/lon valid and fresh
  double lat = 0, lon = 0;           // decimal degrees
  AttitudeAngles att;
  char notice[12] = "";              // short message shown for a few seconds (empty = none)
};
