// InertialLogBox - T-Beam S3 Supreme. main.cpp = orchestration uniquement.
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "board_config.h"
#include "common/types.h"
#include "power/PowerManager.h"
#include "gps/GpsM10S.h"
#include "imu/ImuQmi8658.h"
#include "mag/MagQmc6310.h"
#include "storage/SdCard.h"
#include "display/Display.h"
#include "input/Button.h"
#include "app/Session.h"
#include "app/AttitudeFilter.h"
#include "app/GpsHeading.h"
#include "storage/Settings.h"
#include "storage/DebugLog.h"

static const char *TAG = "MAIN";

static PowerManager power;
static GpsM10S gps;
static ImuQmi8658 imu;
static MagQmc6310 mag;
static SdCard sd;
static Display display;
static Button button;
static Session session;
static AttitudeFilter attitude;
static SPIClass &sharedSpi = SPI;  // default SPI bus (as in the LilyGO SD example), shared by the SD card and the QMI8658 (separate CS pins)
static GpsHeading gpsHeading;  // heading source while MAG_ENABLED is false
static Settings settings;

static uint32_t lastImuUs = 0, lastMagUs = 0, lastDisplayMs = 0, lastPowerMs = 0, lastMagLogMs = 0;
static MagSample lastMag;  // latest magnetic field (uT), fed to the attitude filter (US-003)
static char notice[12] = "";         // short message shown on the display (e.g. zero calibration result)
static uint32_t noticeUntilMs = 0;
static uint32_t lastAttLogMs = 0;

// Shows a short message on the display for NOTICE_MS.
static void setNotice(const char *msg, uint32_t nowMs) {
  snprintf(notice, sizeof(notice), "%s", msg);
  noticeUntilMs = nowMs + 2500;
}

// Long press while idle: measures the roll/pitch zero (box flat) and stores it in NVS.
static void calibrateZero(uint32_t nowMs) {
  if (session.active()) { LOGI(TAG, "zero ignore : session en cours"); return; }
  float r = 0, p = 0;
  if (attitude.captureZero(micros(), r, p) && settings.saveZero(r, p)) {
    LOGI(TAG, "zero roll=%.2f pitch=%.2f enregistre", r, p);
    setNotice("ZERO OK", nowMs);
  } else {
    LOGE(TAG, "zero refuse (capteur invalide, mouvement ou inclinaison trop forte)");
    setNotice("ZERO ERR", nowMs);
  }
}
static PowerStatus pwr;

// DÃ©marre ou arrÃªte la session selon l'Ã©tat courant.
static void toggleSession() {
  if (session.active()) {
    session.stop();
    return;
  }
  if (!sd.isOnline()) { LOGE(TAG, "pas de SD : demarrage impossible"); return; }
  uint16_t id = sd.nextSessionId();
  if (id == 0 || !session.start(id)) LOGE(TAG, "echec demarrage session");
}

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 2000) delay(10);  // console USB optionnelle
  delay(3000);  // native USB CDC re-enumerates on reset: leave time for the monitor to reattach so boot logs are visible (setup only)
  LOGI(TAG, "InertialLogBox demarrage");

  // 1) Alimentation en premier : tout le reste en dÃ©pend.
  power.begin(Wire1);

  // 2) Bus capteurs puis composants.
  Wire.begin(PIN_I2C_SENSOR_SDA, PIN_I2C_SENSOR_SCL, 400000);
  // Shared SPI bus: both chip selects high before anything talks on it.
  pinMode(PIN_IMU_CS, OUTPUT); digitalWrite(PIN_IMU_CS, HIGH);
  pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  sharedSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);  // 4th arg = SS, as in the version that worked before the shared bus
  display.begin(Wire);
  if (DEBUG_SD_LOG) {  // I2C scan of both buses (bench aid)
    for (uint8_t a = 1; a < 127; a++) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) LOGI(TAG, "I2C Wire (17/18): device at 0x%02X", a);
      Wire1.beginTransmission(a);
      if (Wire1.endTransmission() == 0) LOGI(TAG, "I2C Wire1 (42/41): device at 0x%02X", a);
    }
  }
  LOGI(TAG, "init SD");
  if (sd.begin(sharedSpi)) DebugLog::attach();  // DEBUG_SD_LOG=1: writes boot lines buffered in RAM to debug_NNNN.log
  LOGI(TAG, "init IMU (SPI, after the SD)");
  imu.begin(sharedSpi);
  if (MAG_ENABLED) mag.begin(Wire);
  else LOGI(TAG, "magnetometre desactive (MAG_ENABLED=false) : cap deduit du GPS");
  LOGI(TAG, "init GPS");
  gps.begin(Serial1);
  button.begin(PIN_BUTTON);
  attitude.setMagOffset(MAG_OFFSET_UT[0], MAG_OFFSET_UT[1], MAG_OFFSET_UT[2]);
  settings.begin();
  float zr = 0, zp = 0;
  if (settings.loadZero(zr, zp)) {
    attitude.setZero(zr, zp);
    LOGI(TAG, "zero charge roll=%.2f pitch=%.2f", zr, zp);
  }
  pwr = power.read();
}

void loop() {
  uint32_t nowMs = millis();
  uint32_t nowUs = micros();

  switch (button.poll(nowMs)) {
    case ButtonEvent::Short: toggleSession(); break;
    case ButtonEvent::Long: calibrateZero(nowMs); break;
    default: break;
  }
  // GPS : lecture continue (non bloquant) ; la session garde le dernier fix pour la ligne CSV.
  if (gps.update()) {
    session.addGps(gps.fix());
    gpsHeading.update(gps.fix());
  }

  // IMU : cadencÃ©e par IMU_PERIOD_US ; getDataReady() Ã©vite les doublons.
  if ((uint32_t)(nowUs - lastImuUs) >= IMU_PERIOD_US / 2) {
    ImuSample s;
    if (imu.read(s)) {
      lastImuUs = nowUs;
      session.addImu(s);  // accumulÃ© ; la session Ã©crit la moyenne toutes les 100 ms
      bool magFresh = mag.isOnline() && lastMag.t_us != 0 && !lastMag.overflow &&
                      (uint32_t)(nowUs - lastMag.t_us) < ATT_MAG_STALE_US;
      attitude.update(s, magFresh ? &lastMag : nullptr);
    }
  }

  // Magnetometer: polled at half its period to limit traffic on the shared I2C bus.
  if (MAG_ENABLED && (uint32_t)(nowUs - lastMagUs) >= MAG_PERIOD_US / 2) {
    lastMagUs = nowUs;
    mag.read(lastMag);
  }
  // Bench validation aid: print the field once per second (disable with -DLOG_LEVEL=2).
  if ((uint32_t)(nowMs - lastMagLogMs) >= 1000) {
    lastMagLogMs = nowMs;
    if (mag.isOnline()) LOGD(TAG, "mag uT x=%.1f y=%.1f z=%.1f%s", lastMag.mx, lastMag.my, lastMag.mz,
                             lastMag.overflow ? " OVERFLOW" : "");
  }

  AttitudeAngles att = attitude.get(nowUs);
  if (!MAG_ENABLED) {
    // Heading = bearing between two GPS positions (true north); no calibration needed.
    float h = 0;
    att.headingValid = gpsHeading.get(nowMs, h);
    att.heading_deg = h;
    att.headingCalibrated = true;
  }
  session.addAttitude(att);
  if ((uint32_t)(nowMs - lastAttLogMs) >= 1000) {
    lastAttLogMs = nowMs;
    LOGD(TAG, "att roll=%.1f pitch=%.1f hdg=%.0f (%d/%d)", att.roll_deg, att.pitch_deg, att.heading_deg,
         att.rollPitchValid, att.headingValid);
  }

  session.service(nowMs);
  DebugLog::service(nowMs);

  if ((uint32_t)(nowMs - lastPowerMs) >= 5000) {
    lastPowerMs = nowMs;
    pwr = power.read();
    if (session.active() && pwr.percent >= 0 && pwr.percent <= BATTERY_CRITICAL_PERCENT && !pwr.vbus) {
      LOGE(TAG, "batterie critique : arret session");
      session.stop();
    }
  }

  if ((uint32_t)(nowMs - lastDisplayMs) >= DISPLAY_PERIOD_MS) {
    lastDisplayMs = nowMs;
    DisplayInfo d;
    d.recording = session.active();
    d.gpsOnline = gps.isOnline();
    d.imuOnline = imu.isOnline();
    d.sdOnline = sd.isOnline();
    d.gpsFix = gps.fix().valid;
    d.sats = gps.fix().sats;
    d.speed_kn = gps.fix().speed_ms * 1.943844f;
    d.batteryPercent = pwr.percent;
    d.charging = pwr.charging;
    d.elapsed_s = session.elapsedSeconds(nowMs);
    d.rows = session.rows();
    d.magEnabled = MAG_ENABLED;
    d.magOnline = mag.isOnline();
    const GpsFix &f = gps.fix();
    d.posValid = f.valid && (uint32_t)(nowMs - f.t_ms) <= GPS_STALE_MS;
    d.lat = f.lat;
    d.lon = f.lon;
    d.att = att;
    if ((int32_t)(nowMs - noticeUntilMs) < 0) snprintf(d.notice, sizeof(d.notice), "%s", notice);
    display.show(d);
  }
}
