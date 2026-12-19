#pragma once
// GPS-derived heading (US-003, interim source while the magnetometer is disabled): bearing between
// two successive GPS positions. Pure computation: depends only on types.h and board_config.h.
// Fed by main.cpp with every new GpsFix, read by main.cpp which merges it into AttitudeAngles.
//
// The reference is TRUE north (GPS track), not magnetic north, and it is a track over ground:
// it equals the box's heading only when there is little leeway or current. It is not available
// when the box is (almost) stopped.
#include <stdint.h>
#include "common/types.h"

class GpsHeading {
public:
  // Feeds one GPS fix. Call for every new fix (~10 Hz). Non-blocking.
  // Bearing is computed between the previous anchor position and the new one, once they are at
  // least GPS_HDG_MIN_DIST_M apart (a 100 ms baseline is only GPS noise). Fixes slower than
  // GPS_HDG_MIN_SPEED_MS, or invalid, restart the baseline instead of producing a heading.
  void update(const GpsFix &f);

  // Returns true and sets heading_deg (0..360, clockwise from true north) if a heading was
  // computed less than GPS_HDG_HOLD_MS ago. `nowMs` = millis().
  bool get(uint32_t nowMs, float &heading_deg) const;

private:
  bool _anchorValid = false, _hValid = false;
  double _anchorLat = 0, _anchorLon = 0;  // decimal degrees
  float _heading = 0;                     // degrees
  uint32_t _hMs = 0;                      // millis() when _heading was computed
};
