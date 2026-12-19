#include "ImuQmi8658.h"
#include "board_config.h"
#include <SensorQMI8658.hpp>

static const char *TAG = "IMU";
static SensorQMI8658 s_qmi;

bool ImuQmi8658::begin(SPIClass &spi) {
  // CS high until selected: the SD shares this bus.
  pinMode(PIN_IMU_CS, OUTPUT);
  digitalWrite(PIN_IMU_CS, HIGH);

  _online = s_qmi.begin(spi, PIN_IMU_CS, PIN_SD_MOSI, PIN_SD_MISO, PIN_SD_SCK);
  if (!_online) {
    LOGE(TAG, "QMI8658 not found on SPI (CS=%d)", PIN_IMU_CS);
    return false;
  }
  LOGI(TAG, "QMI8658 detecte, ID=0x%02X", s_qmi.getChipID());

  s_qmi.configAccelerometer(SensorQMI8658::ACC_RANGE_4G, SensorQMI8658::ACC_ODR_125Hz,
                            SensorQMI8658::LPF_MODE_0);
  s_qmi.configGyroscope(SensorQMI8658::GYR_RANGE_256DPS, SensorQMI8658::GYR_ODR_112_1Hz,
                        SensorQMI8658::LPF_MODE_3);
  s_qmi.enableAccelerometer();
  s_qmi.enableGyroscope();
  return true;
}

bool ImuQmi8658::read(ImuSample &out) {
  if (!_online || !s_qmi.getDataReady()) return false;

  float a[3], g[3];
  if (!s_qmi.getAccelerometer(a[0], a[1], a[2])) return false;
  if (!s_qmi.getGyroscope(g[0], g[1], g[2])) return false;
  out.t_us = micros();

  // Passage du repère capteur au repère boîtier (X avant, Y tribord, Z bas).
  float ax[3], gx[3];
  for (int i = 0; i < 3; i++) {
    ax[i] = a[IMU_AXIS_MAP[i][0]] * IMU_AXIS_MAP[i][1];
    gx[i] = g[IMU_AXIS_MAP[i][0]] * IMU_AXIS_MAP[i][1];
  }
  out.ax = ax[0]; out.ay = ax[1]; out.az = ax[2];
  out.gx = gx[0]; out.gy = gx[1]; out.gz = gx[2];
  return true;
}
