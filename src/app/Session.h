#pragma once
// Recording session (US-001): formats data (types.h) into ONE CSV file written at LOG_RATE_HZ
// and hands it to CsvFile. Does not depend on any sensor driver.
#include <Arduino.h>
#include "common/types.h"
#include "storage/CsvFile.h"

class Session {
public:
  // Starts session `id`: opens session_NNNN.csv and writes the header. Returns false on failure.
  bool start(uint16_t id);

  // Stops the session and closes the file (flush included).
  void stop();

  // Accumulates one IMU sample (any rate). Ignored if no session is active.
  // The mean of the samples received since the last row is written in the next row.
  void addImu(const ImuSample &s);

  // Stores the latest GPS fix (valid or not). Ignored if no session is active.
  // Called whenever the GPS driver reports a new fix; the row uses the latest stored one.
  void addGps(const GpsFix &f);

  // Stores the latest attitude (roll/pitch/heading). Ignored if no session is active.
  // The row uses the value current at its 100 ms tick (not a mean: headings wrap at 0/360).
  void addAttitude(const AttitudeAngles &a);

  // Writes a row every LOG_PERIOD_MS and flushes periodically. Call in loop(), non-blocking.
  void service(uint32_t nowMs);

  bool active() const { return _active; }
  uint32_t elapsedSeconds(uint32_t nowMs) const { return _active ? (nowMs - _startMs) / 1000 : 0; }
  uint32_t rows() const { return _csv.lines(); }

private:
  void writeRow(uint32_t nowMs, uint32_t rowTimeMs);

  CsvFile _csv;
  bool _active = false;
  uint32_t _startMs = 0;
  uint32_t _nextRowMs = 0;     // time of the next row, ms since session start

  // IMU accumulator for the current window.
  float _sum[6] = {0, 0, 0, 0, 0, 0};
  uint32_t _count = 0;
  float _last[6] = {0, 0, 0, 0, 0, 0};  // last mean, held if a window has no sample
  bool _haveImu = false;

  GpsFix _fix;                 // latest GPS fix
  AttitudeAngles _att;         // latest attitude
};
