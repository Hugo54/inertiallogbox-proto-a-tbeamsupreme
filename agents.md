# agents.md — InertialLogBox on LilyGO T-Beam S3 Supreme

Instructions for agents (AI or human) modifying this repository.
Read in full before making any change.

## 1. Project context

- **Goal**: general-purpose, standalone **inertial logging box**: records GPS + inertial data (accelerometer, gyro, attitude angles) onto a microSD card in a simple CSV, for any project that needs motion data (vehicles, sport, robotics, experiments, boats...). Not tied to one application: keep application-specific logic out of the firmware.
- **Hardware target**: LilyGO **T-Beam S3 Supreme** (ESP32-S3FN8, 8 MB flash, 8 MB QSPI PSRAM), **u-blox MAX-M10S** GPS variant.
- **Language / tooling**: C++ (Arduino framework) under **PlatformIO**. No prior firmware is required: the compiled program *is* the firmware (the ESP32-S3 ROM bootloader cannot be erased).
- **Out of scope**: LoRa/Meshtastic. The SX1262 is **never** initialised or powered.

## 2. Architecture rule #1: one module = one component

> **One `.h/.cpp` file (a pair) per sensor or component. No driver module depends on another driver module.**

```
include/board_config.h        # ONLY source of pins, I2C addresses, rails, tuning constants
src/main.cpp                  # setup()/loop(): orchestration only, no sensor logic
src/common/types.h            # shared data structures (GpsFix, ImuSample, PowerStatus...) with no hardware dependency
src/power/PowerManager.*      # AXP2101 (XPowersLib): rails, battery, charging
src/gps/GpsM10S.*             # u-blox MAX-M10S: UART, UBX config, NMEA parsing
src/imu/ImuQmi8658.*          # QMI8658 (SensorLib): accelerometer + gyro, over SPI (bus shared with the SD)
src/mag/MagQmc6310.*          # QMC6310 (SensorLib): magnetometer (field in uT, body frame)
src/storage/SdCard.*          # microSD mounting (on the shared SPI bus), session numbering
src/storage/CsvFile.*         # buffered writing of a CSV file, periodic flush
src/storage/DebugLog.*       # optional copy of the LOGx logs to /debug_NNNN.log on the SD (DEBUG_SD_LOG=1)
src/storage/Settings.*        # NVS (Preferences): roll/pitch zero offsets
src/display/Display.*         # SH1106 OLED (U8g2), display only
src/input/Button.*            # Start/Stop button (debounce)
src/app/Session.*             # recording: links types.h + CsvFile (never the drivers)
src/app/AttitudeFilter.*      # roll/pitch/heading fusion (IMU + mag), pure computation, no hardware
src/app/GpsHeading.*          # heading from two GPS positions (used while the magnetometer is disabled), pure computation
```

Decoupling rules:

1. A driver `#include`s **only**: `board_config.h`, `common/types.h`, its own third-party library, the Arduino framework.
2. A driver knows nothing about the CSV format, the SD card or the display. It **produces structures** (`types.h`) or **consumes structures**.
3. Buses (`TwoWire`, `HardwareSerial`, `SPIClass`) are **injected** into `begin()` by `main.cpp`. A driver does not create a bus it does not own.
4. Only `main.cpp` and `app/Session.*` know several components. Any "when the GPS has a fix, do X with the IMU" logic lives there.
5. Adding a sensor = adding a new `.h/.cpp` pair + an entry in `board_config.h` + (if needed) a structure in `types.h`. Do not modify the other drivers.
6. Every driver exposes the same shape: `bool begin(...)`, a non-blocking read method (`update()`/`read()`), `bool isOnline() const`.

## 3. Code best practices

- **Non-blocking**: no `delay()` in `loop()` nor in a recording path (allowed only in `setup()`/`begin()`, for power-up delays). Use `millis()`/`micros()` with unsigned subtraction (`(uint32_t)(now - last) >= period`) to handle overflow.
- **No dynamic allocation in the loop** (`String`, `new`, `std::string`): static buffers and `snprintf`.
- **SD writing**: one line = one `snprintf` into a fixed buffer, then a buffered `write`. `flush()` every ~1 s (`SD_FLUSH_INTERVAL_MS`) to limit data loss on abrupt power loss. Never call `flush()` on every line.
- **Explicit errors**: every `begin()` returns `bool`, logged on `Serial` with the module name. No silent failures. Bounded timeouts (no infinite `while(!x)`). A failed component must not prevent the others from working (e.g. no SD → the display says so).
- **Constants**: no pin, I2C address or voltage hard-coded outside `board_config.h`. Do not invent wiring: if a pin is not in the LilyGO docs/schematic, ask.
- **Comments**: every function has a comment explaining its role and subtleties (units, blocking or not, call order).
- **Debug logs**: `LOGE/LOGI/LOGD` macros (see `board_config.h`), can be disabled with `-DLOG_LEVEL=0`. They go through `logEmit()` (`storage/DebugLog.cpp`): Serial, plus `/debug_NNNN.log` on the SD when built with `-DDEBUG_SD_LOG=1` (currently set in `platformio.ini`; boot lines are buffered in RAM until the SD is mounted, flushed about once per second). With `DEBUG_SD_LOG=1`, `setup()` also scans both I²C buses and logs the addresses found. `setup()` waits 3 s (native USB CDC re-enumerates on reset) so a serial monitor can reattach and see the boot logs.
- **Interrupts**: short ISRs (`volatile` flag only), no serial/SD writes inside them.
- **Units** (strict, in `types.h`): acceleration in **g**, angular rate in **°/s**, GPS speed in **m/s**, course in **°**, latitude/longitude in **decimal degrees (double)**, altitude in **m**, time in **µs/ms since the start of the session**.
- **IMU frame**: X forward, Y starboard, Z down. If the board is mounted differently, correct it in a rotation constant (`IMU_AXIS_MAP` in `board_config.h`), **not** in the CSV or anywhere else.
- **Secrets**: no Wi-Fi password or key in versioned code.

## 4. Per-component context

### 4.1 Power — AXP2101 (`power/PowerManager`)
- **`Wire1`** I²C: SDA = GPIO42, SCL = GPIO41, address `0x34`, IRQ = GPIO40.
- **Must be initialised first**: it powers the GPS, microSD, sensors and OLED. Without it, nothing answers on the other buses.
- Rails (from LilyGO's `LoRaBoards.cpp`, to be re-validated on the board):

  | Rail | Usage | State in this project |
  |---|---|---|
  | ALDO1 | Sensors (3.3 V) | ON |
  | ALDO2 | Sensors / OLED (3.3 V) | ON |
  | ALDO3 | LoRa | **OFF** (unused) |
  | ALDO4 | GPS MAX-M10S | ON |
  | BLDO1 / BLDO2 | microSD | ON |
  | DCDC3/4/5 | M.2 interface | OFF (to be tested) |
  | DLDO1/2, DCDC2, VBACKUP | Unused | OFF |

- API: use `XPowersLibInterface*` (the rail methods are protected on the concrete `XPowersAXP2101` class).
- Measurements: battery voltage, battery %, charging in progress, VBUS present. Disable TS measurement (no NTC on the 18650).
- When the battery is first plugged in, a USB-C cable may be needed to "wake up" the PMU.
- Battery: **flat-top, unprotected, 65 mm** 18650 (Samsung 35E, Molicel M35A, Sony VTC6). Observe polarity. Beware of Amazon capacities > 3600 mAh (counterfeits).

### 4.2 GPS — u-blox MAX-M10S (`gps/GpsM10S`)
- UART: `Serial1`, **ESP RX = GPIO9, ESP TX = GPIO8**, EN = GPIO7, PPS = GPIO6.
- Powered by **ALDO4** (via `PowerManager`). UART speed at power-up: **9600 baud**.
- Target: **10 Hz**. 10 Hz in full NMEA exceeds 9600 baud: switch the UART to **115200** and keep only **GGA + RMC** (disable GSA/GSV/GLL/VTG) via `UBX-CFG-VALSET` (RAM layer). The driver tries 115200 then 9600 at startup (the GPS may have stayed at 115200 after a software reset).
- NMEA parsing via TinyGPSPlus (course and ground speed come from RMC).
- The UBX key IDs must be **validated on the bench** (see §8).
- The module keeps its hot state through VBACKUP/battery: the first fix may take a few minutes outdoors with a clear sky view.

### 4.3 IMU — QMI8658 (`imu/ImuQmi8658`)
- **SPI** bus, **shared with the microSD**: SCK = GPIO36, MISO = GPIO37, MOSI = GPIO35, `IMU_CS` = GPIO34. The bus is the default `SPI` object, started once in `main.cpp` (`begin(SCK, MISO, MOSI, PIN_SD_CS)`) and **injected** into both `SdCard::begin()` and `ImuQmi8658::begin()`. No driver may create its own `SPIClass` on these pins (a second bus on the same pins froze `SD.begin()`).
- Both chip selects (`IMU_CS`, `PIN_SD_CS`) are driven HIGH in `main.cpp` before anything talks on the bus. Init order matters: **SD first, then IMU**, then GPS. Validated on the board: IMU detected (`I:ok`) and SD mounted (`SD:ok`). The IMU is **not** on I²C (scan of `Wire`: only `0x3C` OLED, `0x77` BME280, plus `0x7C`/`0x7E` unidentified; `Wire1`: `0x34`, `0x51`).
- `IMU_INT` = GPIO33 (not used yet). Still to verify: no lost CSV rows with the IMU read at ~125 Hz on the same bus as the SD writes.
- Recommended range: accelerometer ±4 g, gyro ±256 °/s, ~112–125 Hz (enough for most human/vehicle motion). Reading driven by `getDataReady()`.
- Mounting: the board must be **rigid** in the enclosure and the enclosure secured to the box, otherwise we measure the board's vibrations rather than the box's.

### 4.4 Storage — microSD (`storage/SdCard`, `storage/CsvFile`)
- SPI **shared with the IMU** (see §4.3): **MOSI = 35, SCK = 36, MISO = 37, CS = 47**, default `SPI` object injected by `main.cpp` (do not share with LoRa). `SD_SPI_HZ` = 20 MHz.
- Slot **under the OLED display**, no card supplied. FAT32, 32 GB max recommended, class A1/V10 sufficient.
- Powered by BLDO1/BLDO2: mount **after** `PowerManager::begin()` + settling time.
- One session = one file `session_NNNN.csv` (auto-incremented number).
- `CsvFile` knows nothing about the content: it receives already-formatted lines.

### 4.5 Display — 1.3" SH1106 OLED (`display/Display`)
- 128×64, I²C `0x3C` on `Wire` (GPIO17/18), powered by the PMU. U8g2 library (`U8G2_SH1106_128X64_NONAME_F_HW_I2C`).
- **Display only**: receives a `DisplayInfo` structure, reads no sensor. Refresh ≤ 2 Hz (a `sendBuffer()` blocks the I²C for ~20 ms and would disturb IMU reading if too frequent).
- Single page, font `6x10`, 6 lines: status + battery / GPS fix, sats, speed / `LAT` / `LON` (signed decimal degrees, 6 decimals) / `R P H` (roll, pitch, heading; `?` after the heading = magnetometer not calibrated; `--` = invalid) / sensor status or a temporary notice (`ZERO OK`/`ZERO ERR`). Spec: [US-002](specs/US-002-display-position-rotation.md).

### 4.6 Button — Start/Stop (`input/Button`)
- **BOOT button = GPIO0** (active low, pull-up). Short press (on release) = session Start/Stop. **Long press (`BUTTON_LONG_MS`, 3 s) while idle** = roll/pitch zero calibration (box flat), stored in NVS through `Settings`; ignored while recording. `Button::poll()` returns a `ButtonEvent` (None/Short/Long).
- GPIO0 held low at reset = download mode: do not press during a reset if you do not want to flash.
- For the final waterproof enclosure: plan an external button or a reed switch + magnet, wired to a free pin (to be confirmed with the user before choosing the pin).

### 4.7 Magnetometer — QMC6310 (`mag/MagQmc6310`)
- Same **`Wire`** I²C bus as the IMU and OLED (GPIO17/18), powered by the PMU. Address `0x1C` (QMC6310U) to be validated with an I²C scan; the N variant (`0x3C`) would clash with the OLED.
- Continuous mode at 50 Hz (`MAG_ODR_HZ`), ±8 G. Produces a `MagSample` (µT, body frame). Polled from `main.cpp` at `MAG_PERIOD_US / 2`.
- Axis mapping `MAG_AXIS_MAP` (board_config.h) is **not validated**: the QMC6310 axes may differ from the QMI8658 ones.
- Needs a **hard/soft-iron calibration** in the final enclosure before the heading can be trusted; keep it away from metal and current-carrying wires.
- **Temporarily disabled** (`MAG_ENABLED=false` in `board_config.h`): not initialised, not polled; the screen shows `M:off`. The heading comes from GPS (`app/GpsHeading`, bearing between two positions ≥ `GPS_HDG_MIN_DIST_M` apart, true north, empty below `GPS_HDG_MIN_SPEED_MS` or after `GPS_HDG_HOLD_MS`). Driver and fusion code are kept for re-activation.
- The field feeds `app/AttitudeFilter` (tilt-compensated heading, magnetic north, no declination), logged in the CSV (see [US-003](specs/US-003-attitude-angles-in-csv.md)). The heading is flagged unreliable (`?` on screen) until `MAG_CALIBRATED` is set after a hard-iron calibration (`MAG_OFFSET_UT`); the calibration routine is not written yet.

### 4.8 Components present but unused
- LoRa SX1262 (**never transmit without an antenna**), BME280, PCF8563 RTC (`RTC_INT` = GPIO14).
- Enabling them = a new dedicated module, like the others.

## 5. Data format

Normative spec: [specs/US-001-single-csv-10hz.md](specs/US-001-single-csv-10hz.md).

One CSV file per session, `session_NNNN.csv`, **one row every 100 ms (10 Hz)**. Mandatory header, `,` separator, decimal point, `\n` line ending.

```
t_ms,utc_date,utc_time,lat_deg,lon_deg,alt_m,speed_ms,course_deg,sats,hdop,fix_age_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps,roll_deg,pitch_deg,heading_deg
```
- `t_ms`: monotonic time since the start of the session (`millis()`), a multiple of `LOG_PERIOD_MS` (100).
- IMU columns: **mean** of all IMU samples (read at ~125 Hz) received during the previous 100 ms. If a window has no sample, the previous mean is repeated.
- GPS columns: latest valid fix. They are **empty** when there is no valid fix or no GPS update for `GPS_STALE_MS`. The row is written anyway.
- Attitude columns (US-003): `roll_deg` (+ = starboard down, 2 decimals), `pitch_deg` (+ = bow up, 2 decimals), `heading_deg` (0–360 clockwise, 1 decimal; true-north GPS bearing while `MAG_ENABLED=false`, magnetic north otherwise). Latest value from `AttitudeFilter` (~125 Hz) sampled at the 100 ms tick, not averaged; roll/pitch zero offset applied. **Empty** if the IMU (or the heading source: GPS motion, or the magnetometer when enabled) is invalid/stale.
- `utc_date` = `YYYY-MM-DD`, `utc_time` = `HH:MM:SS.cc` (GPS). `fix_age_ms` = age of the fix at the time of the row.
- No battery column. No separate IMU or GPS file.
- Any column change: update this section, the spec **and** the README.

## 6. Hardware safety

- 3.3 V logic everywhere. Never connect the 18650 backwards.
- Never enable ALDO3 / transmit over LoRa without an antenna.
- Do not disable DCDC1 (it powers the ESP32 itself).
- Close the session cleanly (`flush` + `close`) on Stop press and if the battery drops below `BATTERY_CRITICAL_PERCENT`.

## 7. Build, upload, test

```powershell
pio run                      # build
pio run -t upload            # upload (USB-C, native USB CDC serial port)
pio device monitor           # serial console, 115200
```
- If the port does not appear: hold **BOOT**, press RESET (or plug in the USB), release → download mode.
- After a change: build, then **explicitly state what has not been validated on the board** (a passing build proves nothing about the hardware).
- Before uploading: identify the COM port and the board; do not assume they are configured.

## 8. To verify on the bench (known state: not tested on hardware)

- [ ] PlatformIO board name: `esp32-s3-devkitc-1` used with manual settings (8 MB flash, QSPI PSRAM). If upload fails, try another memory mode.
- [x] I²C scan on `Wire` (17/18): OLED `0x3C` and BME280 `0x77` found; QMI8658 is **not** on I²C (it is on SPI); QMC6310 (`0x1C`) not found, `0x7C`/`0x7E` unidentified.
- [ ] QMC6310 axes vs IMU axes (`MAG_AXIS_MAP`) and field magnitude plausible (about 25–65 µT) on the serial log.
- [ ] I²C scan on `Wire1` (42/41): AXP2101 `0x34`, PCF8563 `0x51`.
- [ ] Rails actually needed (is DCDC3/4/5 OFF sufficient?).
- [x] QMI8658 on SPI with `IMU_CS` (GPIO34), shared bus with the SD: detected, `I:ok SD:ok` on the screen. Still to check: sustained 10 Hz CSV with no lost rows.
- [ ] UBX keys `CFG-MSGOUT-*`, `CFG-RATE-MEAS`, `CFG-UART1-BAUDRATE` accepted by the MAX-M10S (check with u-center).
- [ ] 10 Hz actually received (count RMC lines/s).
- [ ] SD throughput / row regularity: 10 rows/s with no loss or duplicate for 1 h (IMU read at ~125 Hz internally).
- [ ] Axis maps: `AttitudeFilter` expects a level board to read `az = -1 g` (Z down). With the identity `IMU_AXIS_MAP`, a board lying flat reads `az = +1`, so roll may show ≈180°: fix `IMU_AXIS_MAP` / `MAG_AXIS_MAP`, nowhere else.
- [ ] Roll/pitch signs (starboard down +, bow up +) and accuracy (±2° on a known tilt), no drift over several minutes.
- [ ] Heading from GPS (magnetometer disabled): matches the direction of travel (±10°) at more than 1 kn, empty when stopped, no jump at 0/360°. With the magnetometer re-enabled: heading vs a reference compass (±5°) after hard-iron calibration (not written yet).
- [ ] Long press on BOOT while idle: `ZERO OK` shown, offset persisted after a power cycle; short press still starts/stops; long press while recording is ignored.
- [ ] Display: the 6 lines fit on 128×64 with nothing cut off.
- [ ] Battery life on 18650 (measure, do not estimate).

## 9. References

- LilyGO repository: <https://github.com/Xinyuan-LilyGO/LilyGo-LoRa-Series> (`examples/Factory/utilities.h`, `LoRaBoards.cpp`, PDF schematic `schematic/`).
- Libraries: XPowersLib, SensorLib (lewisxhe), TinyGPSPlus (mikalhart), U8g2 (olikraus).
- Market studies and prototype schematic: see conversation artifacts (not versioned).

## 10. Specifications

Product specs and user stories live in [`specs/`](specs/README.md) (English). Start with the index there.

- **Before** changing behaviour, data format or timing, read the relevant spec: `specs/US-001-single-csv-10hz.md` for logging format and rate.
- Specs say **what** to build; this file says **how** (architecture, style). Do not duplicate content between them.
- If code and a spec disagree, do not choose silently: ask the user.
- A change of behaviour updates the matching spec in the same commit. Tick an acceptance criterion only after validation on the board.
- US-001 (single CSV at 10 Hz), US-002 (screen: position + angles) and US-003 (roll/pitch/heading in the CSV) are implemented: code, §5 and the README match the specs, but **nothing is validated on the board yet**.
