#include "Display.h"
#include "board_config.h"
#include <U8g2lib.h>

static const char *TAG = "OLED";
static U8G2_SH1106_128X64_NONAME_F_HW_I2C s_u8g2(U8G2_R0, U8X8_PIN_NONE);

bool Display::begin(TwoWire &wire) {
  // Vérifie la présence avant d'initialiser U8g2 (qui utilise le Wire global).
  wire.beginTransmission(ADDR_OLED);
  if (wire.endTransmission() != 0) {
    LOGE(TAG, "OLED absent a 0x%02X", ADDR_OLED);
    _online = false;
    return false;
  }
  s_u8g2.begin();
  s_u8g2.setFont(u8g2_font_6x10_tf);
  _online = true;
  return true;
}

void Display::show(const DisplayInfo &i) {
  if (!_online) return;
  char l[48];
  s_u8g2.clearBuffer();

  // Line 1: status + battery
  if (i.recording) snprintf(l, sizeof(l), "REC %02lu:%02lu", (unsigned long)(i.elapsed_s / 60), (unsigned long)(i.elapsed_s % 60));
  else snprintf(l, sizeof(l), "PRET");
  s_u8g2.drawStr(0, 9, l);
  if (i.batteryPercent >= 0) snprintf(l, sizeof(l), "%s%d%%", i.charging ? "+" : "", i.batteryPercent);
  else snprintf(l, sizeof(l), "USB");
  s_u8g2.drawStr(128 - s_u8g2.getStrWidth(l), 9, l);

  // Line 2: GPS status and speed
  snprintf(l, sizeof(l), "GPS:%s %u  %.1f kn", i.gpsOnline ? (i.gpsFix ? "FIX" : "...") : "HS", i.sats, i.speed_kn);
  s_u8g2.drawStr(0, 19, l);

  // Lines 3-4: position, signed decimal degrees, 6 decimals ("--" without a fresh fix)
  if (i.posValid) snprintf(l, sizeof(l), "LAT %+.6f", i.lat);
  else snprintf(l, sizeof(l), "LAT --");
  s_u8g2.drawStr(0, 29, l);
  if (i.posValid) snprintf(l, sizeof(l), "LON %+.6f", i.lon);
  else snprintf(l, sizeof(l), "LON --");
  s_u8g2.drawStr(0, 39, l);

  // Line 5: roll / pitch / heading ("?" = magnetometer not calibrated)
  char r[10], p[10], h[10];
  if (i.att.rollPitchValid) {
    snprintf(r, sizeof(r), "%+.1f", i.att.roll_deg);
    snprintf(p, sizeof(p), "%+.1f", i.att.pitch_deg);
  } else {
    snprintf(r, sizeof(r), "--");
    snprintf(p, sizeof(p), "--");
  }
  if (i.att.headingValid) snprintf(h, sizeof(h), "%03.0f%s", i.att.heading_deg, i.att.headingCalibrated ? "" : "?");
  else snprintf(h, sizeof(h), "--");
  snprintf(l, sizeof(l), "R%s P%s H%s", r, p, h);
  s_u8g2.drawStr(0, 49, l);

  // Line 6: temporary notice, else sensor status
  if (i.notice[0]) snprintf(l, sizeof(l), "%s", i.notice);
  else snprintf(l, sizeof(l), "I:%s M:%s SD:%s", i.imuOnline ? "ok" : "HS", i.magEnabled ? (i.magOnline ? "ok" : "HS") : "off", i.sdOnline ? "ok" : "HS");
  s_u8g2.drawStr(0, 59, l);
  s_u8g2.sendBuffer();
}
