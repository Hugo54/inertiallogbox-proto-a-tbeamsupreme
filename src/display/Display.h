#pragma once
// Module affichage : OLED SH1106 128x64 (I2C). Affichage seul.
#include <Arduino.h>
#include <Wire.h>
#include "common/types.h"

class Display {
public:
  // Initialise l'écran sur le bus déjà démarré (Wire). Les rails doivent être actifs.
  bool begin(TwoWire &wire);

  // Dessine l'état. Bloque ~20 ms (transfert I2C) : à appeler ≤ 2 Hz.
  void show(const DisplayInfo &info);

  bool isOnline() const { return _online; }

private:
  bool _online = false;
};
