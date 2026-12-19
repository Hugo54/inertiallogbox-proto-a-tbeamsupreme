#include "Session.h"
#include "board_config.h"

static const char *TAG = "SES";

// Header of session_NNNN.csv. Keep in sync with specs/US-001 and agents.md section 5.
static const char *CSV_HEADER =
    "t_ms,utc_date,utc_time,lat_deg,lon_deg,alt_m,speed_ms,course_deg,sats,hdop,fix_age_ms,"
    "ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps,roll_deg,pitch_deg,heading_deg";

// Starts a session: opens the single CSV file. Row timing is relative to this call.
bool Session::start(uint16_t id) {
  if (_active) return true;
  char path[24];
  snprintf(path, sizeof(path), "/session_%04u.csv", id);
  if (!_csv.open(path, CSV_HEADER)) return false;
  for (int i = 0; i < 6; i++) { _sum[i] = 0; _last[i] = 0; }
  _count = 0;
  _haveImu = false;
  _fix = GpsFix();
  _att = AttitudeAngles();
  _startMs = millis();
  _nextRowMs = LOG_PERIOD_MS;
  _active = true;
  LOGI(TAG, "session %u started", id);
  return true;
}

// Stops the session and closes the file (flush + close).
void Session::stop() {
  if (!_active) return;
  _csv.close();
  _active = false;
  LOGI(TAG, "session stopped");
}

// Adds one IMU sample to the current 100 ms window. Units: g and deg/s.
void Session::addImu(const ImuSample &s) {
  if (!_active) return;
  _sum[0] += s.ax; _sum[1] += s.ay; _sum[2] += s.az;
  _sum[3] += s.gx; _sum[4] += s.gy; _sum[5] += s.gz;
  _count++;
}

// Keeps the latest fix; the next row reports it (empty columns if it is invalid or stale).
void Session::addGps(const GpsFix &f) {
  if (!_active) return;
  _fix = f;
}

// Keeps the latest attitude; the next row reports it (empty columns if invalid).
void Session::addAttitude(const AttitudeAngles &a) {
  if (!_active) return;
  _att = a;
}

// Writes one row at the given tick. nowMs = millis(); rowTimeMs = row timestamp since start.
// Uses a fixed buffer, no dynamic allocation. IMU = mean of the window (REQ-LOG-10).
void Session::writeRow(uint32_t nowMs, uint32_t rowTimeMs) {
  if (_count > 0) {
    for (int i = 0; i < 6; i++) { _last[i] = _sum[i] / (float)_count; _sum[i] = 0; }
    _count = 0;
    _haveImu = true;
  }  // otherwise the previous mean is held

  char imu[96];
  if (_haveImu) {
    snprintf(imu, sizeof(imu), "%.4f,%.4f,%.4f,%.3f,%.3f,%.3f",
             _last[0], _last[1], _last[2], _last[3], _last[4], _last[5]);
  } else {
    snprintf(imu, sizeof(imu), ",,,,,");  // IMU offline: empty columns
  }

  // Attitude columns: roll, pitch, heading. Each is empty when not valid.
  char att[40];
  {
    char r[12] = "", p[12] = "", h[12] = "";
    if (_att.rollPitchValid) {
      snprintf(r, sizeof(r), "%.2f", _att.roll_deg);
      snprintf(p, sizeof(p), "%.2f", _att.pitch_deg);
    }
    if (_att.headingValid) snprintf(h, sizeof(h), "%.1f", _att.heading_deg);
    snprintf(att, sizeof(att), "%s,%s,%s", r, p, h);
  }

  char l[320];
  uint32_t fixAgeSinceRx = (uint32_t)(nowMs - _fix.t_ms);
  bool gpsOk = _fix.valid && fixAgeSinceRx <= GPS_STALE_MS;
  if (gpsOk) {
    snprintf(l, sizeof(l), "%lu,%04u-%02u-%02u,%02u:%02u:%02u.%02u,%.7f,%.7f,%.1f,%.2f,%.1f,%u,%.2f,%lu,%s,%s",
             (unsigned long)rowTimeMs, _fix.year, _fix.month, _fix.day, _fix.hour, _fix.minute,
             _fix.second, _fix.centisecond, _fix.lat, _fix.lon, _fix.alt_m, _fix.speed_ms,
             _fix.course_deg, _fix.sats, _fix.hdop, (unsigned long)(_fix.age_ms + fixAgeSinceRx), imu, att);
  } else {
    snprintf(l, sizeof(l), "%lu,,,,,,,,,,,%s,%s", (unsigned long)rowTimeMs, imu, att);  // 10 empty GPS columns
  }
  _csv.writeLine(l);
}

// Emits a row each time the tick is due (one per call at most, so a late loop catches up
// without a burst), then lets CsvFile flush periodically.
void Session::service(uint32_t nowMs) {
  if (!_active) return;
  if ((uint32_t)(nowMs - _startMs) >= _nextRowMs) {
    writeRow(nowMs, _nextRowMs);
    _nextRowMs += LOG_PERIOD_MS;
  }
  _csv.service(nowMs);
}
