#pragma once
// Module GPS : u-blox MAX-M10S (UART, NMEA, config UBX 10 Hz).
#include <Arduino.h>
#include <HardwareSerial.h>
#include "common/types.h"

class GpsM10S {
public:
  // Détecte la vitesse UART (115200 puis 9600), configure 10 Hz / GGA+RMC /
  // 115200 bauds. BLOQUANT (~quelques secondes max) : à appeler en setup().
  // Le GPS doit déjà être alimenté (ALDO4).
  bool begin(HardwareSerial &serial);

  // Consomme les octets disponibles. Non bloquant. Retourne true si une
  // nouvelle position (RMC) vient d'être décodée.
  bool update();

  // Dernière position connue.
  const GpsFix &fix() const { return _fix; }

  bool isOnline() const { return _online; }

private:
  bool probeBaud(uint32_t baud, uint32_t timeoutMs);
  void sendValset(const uint32_t *keys, const uint8_t *sizes, const uint32_t *values, size_t n);
  void applyConfig();

  HardwareSerial *_ser = nullptr;
  GpsFix _fix;
  bool _online = false;
};
