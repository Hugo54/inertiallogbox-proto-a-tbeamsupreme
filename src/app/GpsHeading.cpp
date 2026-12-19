#include "GpsHeading.h"
#include "board_config.h"
#include <math.h>

static const double DEG2RAD = 0.017453292519943295;
static const double M_PER_DEG_LAT = 111320.0;  // metres per degree of latitude (spherical approximation)

void GpsHeading::update(const GpsFix &f) {
  if (!f.valid || f.speed_ms < GPS_HDG_MIN_SPEED_MS) {
    // No usable motion: restart the baseline from here (if the fix is valid) so that a stale
    // anchor does not give a bearing over a long, curved path later.
    _anchorValid = f.valid;
    _anchorLat = f.lat;
    _anchorLon = f.lon;
    return;
  }
  if (!_anchorValid) {
    _anchorValid = true;
    _anchorLat = f.lat;
    _anchorLon = f.lon;
    return;
  }
  // Local flat-earth approximation: fine over a few metres.
  const double dN = (f.lat - _anchorLat) * M_PER_DEG_LAT;
  const double dE = (f.lon - _anchorLon) * M_PER_DEG_LAT * cos(f.lat * DEG2RAD);
  if (sqrt(dN * dN + dE * dE) < GPS_HDG_MIN_DIST_M) return;  // keep the anchor, wait for more distance

  float h = (float)(atan2(dE, dN) / DEG2RAD);  // clockwise from north
  if (h < 0.0f) h += 360.0f;
  _heading = h;
  _hMs = f.t_ms;
  _hValid = true;
  _anchorLat = f.lat;
  _anchorLon = f.lon;
}

bool GpsHeading::get(uint32_t nowMs, float &heading_deg) const {
  if (!_hValid || (uint32_t)(nowMs - _hMs) > GPS_HDG_HOLD_MS) return false;
  heading_deg = _heading;
  return true;
}
