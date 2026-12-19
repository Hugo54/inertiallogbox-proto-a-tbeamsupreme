#include "GpsM10S.h"
#include "board_config.h"
#include <TinyGPSPlus.h>

static const char *TAG = "GPS";
static TinyGPSPlus s_nmea;

// Clés UBX-CFG (génération M10, interface VALSET). A valider avec u-center.
static const uint32_t KEY_RATE_MEAS     = 0x30210001;  // U2 : période de mesure (ms)
static const uint32_t KEY_UART1_BAUD    = 0x40520001;  // U4
static const uint32_t KEY_MSG_GGA       = 0x209100bb;  // U1
static const uint32_t KEY_MSG_RMC       = 0x209100ac;
static const uint32_t KEY_MSG_GLL       = 0x209100ca;
static const uint32_t KEY_MSG_GSA       = 0x209100c0;
static const uint32_t KEY_MSG_GSV       = 0x209100c5;
static const uint32_t KEY_MSG_VTG       = 0x209100b1;

// Envoie un UBX-CFG-VALSET (couche RAM) avec n paires clé/valeur.
// sizes[i] = taille en octets de la valeur (1, 2 ou 4).
void GpsM10S::sendValset(const uint32_t *keys, const uint8_t *sizes, const uint32_t *values, size_t n) {
  uint8_t buf[128];
  size_t p = 0;
  buf[p++] = 0xB5; buf[p++] = 0x62; buf[p++] = 0x06; buf[p++] = 0x8A;
  size_t lenPos = p; p += 2;
  size_t payloadStart = p;
  buf[p++] = 0x00;  // version
  buf[p++] = 0x01;  // couche RAM
  buf[p++] = 0x00; buf[p++] = 0x00;  // réservé
  for (size_t i = 0; i < n; i++) {
    for (int b = 0; b < 4; b++) buf[p++] = (keys[i] >> (8 * b)) & 0xFF;
    for (int b = 0; b < sizes[i]; b++) buf[p++] = (values[i] >> (8 * b)) & 0xFF;
  }
  uint16_t len = p - payloadStart;
  buf[lenPos] = len & 0xFF; buf[lenPos + 1] = len >> 8;
  uint8_t ckA = 0, ckB = 0;
  for (size_t i = 2; i < p; i++) { ckA += buf[i]; ckB += ckA; }
  buf[p++] = ckA; buf[p++] = ckB;
  _ser->write(buf, p);
  _ser->flush();
}

// Écoute le port pendant timeoutMs : true si un '$' (début NMEA) est reçu.
bool GpsM10S::probeBaud(uint32_t baud, uint32_t timeoutMs) {
  _ser->updateBaudRate(baud);
  while (_ser->available()) _ser->read();
  uint32_t t0 = millis();
  while (millis() - t0 < timeoutMs) {
    while (_ser->available()) {
      if (_ser->read() == '$') return true;
    }
    delay(2);
  }
  return false;
}

// 10 Hz, uniquement GGA + RMC, UART à 115200 bauds.
void GpsM10S::applyConfig() {
  const uint32_t keys[]   = {KEY_MSG_GGA, KEY_MSG_RMC, KEY_MSG_GLL, KEY_MSG_GSA, KEY_MSG_GSV, KEY_MSG_VTG, KEY_RATE_MEAS};
  const uint8_t  sizes[]  = {1, 1, 1, 1, 1, 1, 2};
  const uint32_t values[] = {1, 1, 0, 0, 0, 0, GPS_RATE_MS};
  sendValset(keys, sizes, values, 7);
  delay(100);

  const uint32_t bk[] = {KEY_UART1_BAUD};
  const uint8_t  bs[] = {4};
  const uint32_t bv[] = {GPS_BAUD_FAST};
  sendValset(bk, bs, bv, 1);
  delay(100);
  _ser->updateBaudRate(GPS_BAUD_FAST);
}

bool GpsM10S::begin(HardwareSerial &serial) {
  _ser = &serial;
  _ser->setRxBufferSize(4096);
  _ser->begin(GPS_BAUD_DEFAULT, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);

  // Le module démarre à 9600 mais peut être resté à 115200 après un reset logiciel.
  uint32_t found = 0;
  const uint32_t candidates[] = {GPS_BAUD_FAST, GPS_BAUD_DEFAULT};
  for (uint32_t b : candidates) {
    if (probeBaud(b, 1500)) { found = b; break; }
  }
  if (!found) {
    LOGE(TAG, "aucune trame NMEA recue (RX=%d TX=%d). Rail ALDO4 actif ?", PIN_GPS_RX, PIN_GPS_TX);
    _online = false;
    return false;
  }
  LOGI(TAG, "NMEA detecte a %lu bauds", (unsigned long)found);
  applyConfig();
  _online = true;
  return true;
}

bool GpsM10S::update() {
  if (!_online) return false;
  bool newFix = false;
  while (_ser->available()) {
    s_nmea.encode(_ser->read());
    // La date n'est mise à jour que par RMC : un seul déclenchement par époque.
    if (s_nmea.date.isUpdated()) {
      _fix.t_ms = millis();
      _fix.valid = s_nmea.location.isValid() && s_nmea.date.isValid();
      _fix.year = s_nmea.date.year();
      _fix.month = s_nmea.date.month();
      _fix.day = s_nmea.date.day();
      _fix.hour = s_nmea.time.hour();
      _fix.minute = s_nmea.time.minute();
      _fix.second = s_nmea.time.second();
      _fix.centisecond = s_nmea.time.centisecond();
      _fix.lat = s_nmea.location.lat();
      _fix.lon = s_nmea.location.lng();
      _fix.alt_m = s_nmea.altitude.meters();
      _fix.speed_ms = s_nmea.speed.mps();
      _fix.course_deg = s_nmea.course.deg();
      _fix.sats = s_nmea.satellites.value();
      _fix.hdop = s_nmea.hdop.hdop();
      _fix.age_ms = s_nmea.location.age();
      newFix = true;
    }
  }
  return newFix;
}
