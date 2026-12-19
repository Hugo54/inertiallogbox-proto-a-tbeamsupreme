#include "SdCard.h"
#include "board_config.h"
#include <SD.h>

static const char *TAG = "SD";

// `spi` is the shared bus (started by main.cpp, also used by the IMU).
bool SdCard::begin(SPIClass &spi) {
  _online = SD.begin(PIN_SD_CS, spi, SD_SPI_HZ);
  if (!_online || SD.cardType() == CARD_NONE) {
    LOGE(TAG, "carte absente ou illisible (CS=%d)", PIN_SD_CS);
    _online = false;
    return false;
  }
  LOGI(TAG, "carte OK, %llu Mo", SD.cardSize() / (1024ULL * 1024ULL));
  return true;
}

uint16_t SdCard::nextSessionId() {
  if (!_online) return 0;
  char path[24];
  for (uint16_t id = 1; id < 10000; id++) {
    snprintf(path, sizeof(path), "/session_%04u.csv", id);
    if (!SD.exists(path)) return id;
  }
  return 0;
}
