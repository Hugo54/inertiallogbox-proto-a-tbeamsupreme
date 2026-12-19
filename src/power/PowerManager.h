#pragma once
// Module alimentation : AXP2101 (rails, batterie, charge).
#include <Arduino.h>
#include <Wire.h>
#include "common/types.h"

class PowerManager {
public:
  // Initialise l'AXP2101 sur le bus fourni (Wire1) et active les rails
  // nécessaires (GPS, SD, capteurs). BLOQUANT (~300 ms) : à appeler en setup().
  bool begin(TwoWire &wire);

  // Lit tension/% batterie, charge et présence USB. Non bloquant (I2C court).
  PowerStatus read();

  bool isOnline() const { return _online; }

private:
  bool _online = false;
};
