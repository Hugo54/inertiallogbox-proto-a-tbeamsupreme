#include "PowerManager.h"
#include "board_config.h"

#include <XPowersLib.h>

static const char *TAG = "PMU";
// Pointeur d'interface : les méthodes de rails sont publiques via XPowersLibInterface.
static XPowersLibInterface *s_pmu = nullptr;

// RÃ¨gle un rail Ã  3,3 V et l'active.
static void enableRail(uint8_t channel) {
  s_pmu->setPowerChannelVoltage(channel, 3300);
  s_pmu->enablePowerOutput(channel);
}

bool PowerManager::begin(TwoWire &wire) {
  s_pmu = new XPowersAXP2101(wire, PIN_I2C_PMU_SDA, PIN_I2C_PMU_SCL, ADDR_AXP2101);
  _online = s_pmu->init();
  if (!_online) {
    LOGE(TAG, "AXP2101 introuvable (Wire1 SDA=%d SCL=%d). USB-C a brancher pour reveiller le PMU ?",
         PIN_I2C_PMU_SDA, PIN_I2C_PMU_SCL);
    return false;
  }

  // Pas de NTC sur l'accu 18650 : sans cela la charge peut Ãªtre refusÃ©e.
  s_pmu->disableTSPinMeasure();

  // RedÃ©marrage Ã  froid des rails SD/capteurs pour Ã©viter un bus bloquÃ©
  // aprÃ¨s un reset logiciel (mÃªme sÃ©quence que l'exemple LilyGO).
  s_pmu->disablePowerOutput(XPOWERS_ALDO1);
  s_pmu->disablePowerOutput(XPOWERS_ALDO2);
  s_pmu->disablePowerOutput(XPOWERS_BLDO1);
  s_pmu->disablePowerOutput(XPOWERS_BLDO2);
  delay(250);

  enableRail(XPOWERS_ALDO1);   // capteurs
  enableRail(XPOWERS_ALDO2);   // capteurs / OLED
  enableRail(XPOWERS_ALDO4);   // GPS
  enableRail(XPOWERS_BLDO1);   // microSD
  enableRail(XPOWERS_BLDO2);   // microSD

  // Rails inutilisÃ©s : LoRa coupÃ© volontairement (jamais d'Ã©mission).
  s_pmu->disablePowerOutput(XPOWERS_ALDO3);
  s_pmu->disablePowerOutput(XPOWERS_DCDC2);
  s_pmu->disablePowerOutput(XPOWERS_DLDO1);
  s_pmu->disablePowerOutput(XPOWERS_DLDO2);

  // Mesures nÃ©cessaires pour tension batterie / VBUS.
  s_pmu->enableBattDetection();
  s_pmu->enableVbusVoltageMeasure();
  s_pmu->enableBattVoltageMeasure();

  delay(100);  // stabilisation des rails avant de parler aux pÃ©riphÃ©riques
  LOGI(TAG, "AXP2101 OK, rails actives");
  return true;
}

PowerStatus PowerManager::read() {
  PowerStatus st;
  if (!_online) return st;
  st.vbat_mv  = s_pmu->getBattVoltage();
  st.percent  = s_pmu->isBatteryConnect() ? (int8_t)s_pmu->getBatteryPercent() : -1;
  st.charging = s_pmu->isCharging();
  st.vbus     = s_pmu->isVbusIn();
  return st;
}

