#include "Settings.h"
#include "board_config.h"
#include <Preferences.h>

static const char *TAG = "SET";
static Preferences s_prefs;

bool Settings::begin() {
  _online = s_prefs.begin("inertlog", false);
  if (!_online) LOGE(TAG, "NVS storage unavailable: zero offsets will not be saved");
  return _online;
}

bool Settings::loadZero(float &roll_deg, float &pitch_deg) {
  if (!_online || !s_prefs.isKey("zero_roll") || !s_prefs.isKey("zero_pitch")) return false;
  roll_deg = s_prefs.getFloat("zero_roll", 0.0f);
  pitch_deg = s_prefs.getFloat("zero_pitch", 0.0f);
  return true;
}

bool Settings::saveZero(float roll_deg, float pitch_deg) {
  if (!_online) return false;
  const size_t a = s_prefs.putFloat("zero_roll", roll_deg);
  const size_t b = s_prefs.putFloat("zero_pitch", pitch_deg);
  return a == sizeof(float) && b == sizeof(float);
}
