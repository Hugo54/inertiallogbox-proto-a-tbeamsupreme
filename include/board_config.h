#pragma once
// ============================================================================
// board_config.h : SEULE source des broches, adresses et réglages.
// Source des broches : LilyGo-LoRa-Series / examples/Factory/utilities.h
// (section T_BEAM_S3_SUPREME). A revalider sur la carte (voir agents.md §8).
// ============================================================================
#include <Arduino.h>

// ---- Journalisation debug (0 = rien, 1 = erreurs, 2 = +infos, 3 = +debug) ----
#ifndef LOG_LEVEL
#define LOG_LEVEL 3
#endif
// Copie des logs sur la SD (debug_NNNN.log) : -DDEBUG_SD_LOG=1. Tampon RAM avant le montage de la SD.
#ifndef DEBUG_SD_LOG
#define DEBUG_SD_LOG 0
#endif
// Implemented in storage/DebugLog.cpp: prints on Serial and, if enabled, to the SD log.
void logEmit(const char *level, const char *tag, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
// `tag` est une variable const char* (not a literal).
#define LOGE(tag, fmt, ...) do { if (LOG_LEVEL >= 1) logEmit("E", tag, fmt, ##__VA_ARGS__); } while (0)
#define LOGI(tag, fmt, ...) do { if (LOG_LEVEL >= 2) logEmit("I", tag, fmt, ##__VA_ARGS__); } while (0)
#define LOGD(tag, fmt, ...) do { if (LOG_LEVEL >= 3) logEmit("D", tag, fmt, ##__VA_ARGS__); } while (0)
// ---- Bus I2C "capteurs" (Wire) : IMU, OLED, magnétomètre, BME280 ----
constexpr int PIN_I2C_SENSOR_SDA = 17;
constexpr int PIN_I2C_SENSOR_SCL = 18;

// ---- Bus I2C "PMU" (Wire1) : AXP2101, RTC PCF8563 ----
constexpr int PIN_I2C_PMU_SDA = 42;
constexpr int PIN_I2C_PMU_SCL = 41;
constexpr int PIN_PMU_IRQ     = 40;
constexpr uint8_t ADDR_AXP2101 = 0x34;

// ---- GPS u-blox MAX-M10S (UART1) ----
constexpr int PIN_GPS_RX   = 9;   // broche ESP32 qui REÇOIT (relié au TX du GPS)
constexpr int PIN_GPS_TX   = 8;   // broche ESP32 qui ENVOIE (relié au RX du GPS)
constexpr int PIN_GPS_EN   = 7;
constexpr int PIN_GPS_PPS  = 6;
constexpr uint32_t GPS_BAUD_DEFAULT = 9600;    // vitesse d'origine du module
constexpr uint32_t GPS_BAUD_FAST    = 115200;  // vitesse requise pour 10 Hz
constexpr uint16_t GPS_RATE_MS      = 100;     // 100 ms = 10 Hz
constexpr uint32_t GPS_STALE_MS     = 2000;    // GPS columns left empty if no GPS update for this long

// ---- IMU QMI8658 ----
constexpr uint8_t ADDR_QMI8658 = 0x6B;         // 0x6A possible : à valider par scan I2C
constexpr int PIN_IMU_CS  = 34;                // SPI chip select, shared bus with SD (formerly: IMU piloté en I2C)
constexpr int PIN_IMU_INT = 33;
constexpr uint32_t IMU_PERIOD_US = 8000;       // lecture ~125 Hz (moyennée par ligne CSV, voir LOG_PERIOD_MS)
// Remapping des axes (repère boîtier : X avant, Y tribord, Z bas).
// Chaque entrée = (indice axe capteur 0..2, signe +1/-1) pour X, Y, Z bateau.
constexpr int8_t IMU_AXIS_MAP[3][2] = { {0, +1}, {1, +1}, {2, +1} };

// ---- Magnetometer QMC6310 (same I2C bus as the IMU and OLED: Wire) ----
// Temporarily DISABLED: the heading comes from GPS (see GPS_HDG_* below). The driver and the
// fusion code are kept; set to true to re-enable them (then validate axes and calibration).
constexpr bool MAG_ENABLED = false;
constexpr uint8_t ADDR_QMC6310 = 0x1C;         // QMC6310U; to validate with an I2C scan (0x3C = N variant, clashes with OLED)
constexpr float MAG_ODR_HZ = 50.0f;            // allowed: 10, 50, 100, 200
constexpr uint32_t MAG_PERIOD_US = 20000;      // 50 Hz
// Axis mapping to the body frame (same format as IMU_AXIS_MAP). NOT validated: the QMC6310 axes
// may differ from the QMI8658 ones. Check on the bench (rotate the box, compare with the IMU).
constexpr int8_t MAG_AXIS_MAP[3][2] = { {0, +1}, {1, +1}, {2, +1} };
// Hard-iron offset (uT) subtracted from the field. Zeros = not calibrated; set MAG_CALIBRATED
// to true once real offsets are measured in the final enclosure (heading is flagged until then).
constexpr float MAG_OFFSET_UT[3] = {0.0f, 0.0f, 0.0f};
constexpr bool MAG_CALIBRATED = false;

// ---- Attitude (roll / pitch / heading), see specs/US-003 ----
constexpr float ATT_TAU_S = 2.0f;              // roll/pitch: accelerometer correction time constant
constexpr float ATT_HEADING_TAU_S = 1.0f;      // heading: magnetometer correction time constant
constexpr float ATT_ACC_GATE_G = 0.3f;         // accelerometer used only if | |a| - 1 g | <= this
constexpr uint32_t ATT_STALE_US = 500000;      // roll/pitch invalid if no IMU sample for this long
constexpr uint32_t ATT_MAG_STALE_US = 1000000; // heading invalid if no magnetometer sample for this long
constexpr float ATT_ZERO_MAX_DEG = 15.0f;      // zero calibration refused if tilted more than this
constexpr float ATT_ZERO_MAX_RATE_DPS = 5.0f;  // ... or if rotating faster than this

// ---- Heading from GPS (used while MAG_ENABLED is false), see specs/US-003 ----
constexpr float GPS_HDG_MIN_DIST_M = 3.0f;      // bearing computed between two positions at least this far apart
constexpr float GPS_HDG_MIN_SPEED_MS = 0.5f;    // no heading below this ground speed (about 1 kn)
constexpr uint32_t GPS_HDG_HOLD_MS = 5000;      // heading kept this long after the last computation, then invalid

// ---- microSD (SPI dédié) ----
constexpr int PIN_SD_MOSI = 35;
constexpr int PIN_SD_SCK  = 36;
constexpr int PIN_SD_MISO = 37;
constexpr int PIN_SD_CS   = 47;
constexpr uint32_t SD_SPI_HZ = 20000000;
constexpr uint32_t SD_FLUSH_INTERVAL_MS = 1000;
constexpr uint32_t LOG_PERIOD_MS = 100;        // one CSV row every 100 ms = 10 Hz (US-001)

// ---- OLED SH1106 ----
constexpr uint8_t ADDR_OLED = 0x3C;
constexpr uint32_t DISPLAY_PERIOD_MS = 500;    // ≤ 2 Hz

// ---- Bouton Start/Stop (BOOT) ----
constexpr int PIN_BUTTON = 0;                  // actif bas
constexpr uint32_t BUTTON_DEBOUNCE_MS = 40;
constexpr uint32_t BUTTON_LONG_MS = 3000;      // long press = roll/pitch zero calibration (idle only)

// ---- Batterie ----
constexpr uint8_t BATTERY_CRITICAL_PERCENT = 5;
