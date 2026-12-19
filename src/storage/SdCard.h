#pragma once
// Module stockage : montage de la microSD (SPI dédié) et numérotation des sessions.
#include <Arduino.h>
#include <SPI.h>

class SdCard {
public:
  // Monte la carte (FAT32). Les rails BLDO1/2 doivent être actifs. Bloquant
  // brièvement (initialisation de la carte).
  bool begin(SPIClass &spi);

  // Cherche le prochain numéro de session libre (session_NNNN.csv).
  // Retourne 0 si la carte n'est pas montée.
  uint16_t nextSessionId();

  bool isOnline() const { return _online; }

private:
  bool _online = false;
};
