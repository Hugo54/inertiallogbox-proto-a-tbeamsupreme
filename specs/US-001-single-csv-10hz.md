# US-001 — Single CSV file logged at 10 Hz

**Status:** implemented (not validated on the board)

## User story

As a user of the inertial box (any project needing motion data), I want all recorded information (GPS and inertial data) written into **one CSV file at 10 Hz**, so that I can open a session directly in a spreadsheet or script without having to align several files.

## Why

- One row = one instant: no re-alignment between files.
- 10 Hz matches the GPS output rate (`GPS_RATE_MS = 100`), so every row can carry a fresh GPS fix.
- Smaller files and lower SD write load than 125 Hz IMU logging.

## Requirements

| ID | Requirement |
|---|---|
| REQ-LOG-01 | A session produces exactly **one** CSV file: `session_NNNN.csv` (auto-incremented number). |
| REQ-LOG-02 | The file contains **one row every 100 ms** (10 Hz), driven by the ESP32 clock, from Start to Stop. |
| REQ-LOG-03 | Each row contains all available information: GPS fields and IMU fields (see columns below). |
| REQ-LOG-04 | A row is written even when there is no valid GPS fix; GPS columns are then left **empty**. IMU columns are filled (empty only if the IMU is offline). |
| REQ-LOG-05 | The first line is the header. Separator `,`, decimal point `.`, line ending `\n`. |
| REQ-LOG-06 | Units follow `agents.md` §3: g, °/s, m/s, °, decimal degrees, m. |
| REQ-LOG-07 | `t_ms` is monotonic time since the start of the session, same origin for every row. |
| REQ-LOG-08 | No row is lost or duplicated for a full session of at least 1 h. |
| REQ-LOG-09 | Data is flushed about once per second (`SD_FLUSH_INTERVAL_MS`) and the file is closed cleanly on Stop or critical battery. |
| REQ-LOG-10 | Each IMU value is the mean of the IMU samples from the previous 100 ms window (see Decisions). |

## Columns

```
t_ms,utc_date,utc_time,lat_deg,lon_deg,alt_m,speed_ms,course_deg,sats,hdop,fix_age_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps,roll_deg,pitch_deg,heading_deg
```

### Column reference

| Column | Full name | Unit / format | Description | Possible use |
|---|---|---|---|---|
| `t_ms` | Time since session start | ms (multiple of 100) | Monotonic ESP32 clock (`millis()`) since Start; same origin for every row. | Common time axis for all data; check row regularity; sync with video or other logs. |
| `utc_date` | UTC date (GPS) | `YYYY-MM-DD` | Date from the GPS. Empty without a valid fix. | Absolute dating of a session; sorting/archiving sessions. |
| `utc_time` | UTC time (GPS) | `HH:MM:SS.cc` | Time of day in UTC from the GPS, centisecond resolution. Empty without a valid fix. | Align with external data (video, other sensors, weather) on a real clock. |
| `lat_deg` | Latitude | decimal degrees (+N / −S) | Latitude of the latest valid fix. | Plotting the track on a map; distance and route computation. |
| `lon_deg` | Longitude | decimal degrees (+E / −W) | Longitude of the latest valid fix. | Same as latitude; geofencing, lap/section detection. |
| `alt_m` | Altitude | m | Altitude above mean sea level from the GPS (less accurate than lat/lon). | Elevation profile, climb/descent. |
| `speed_ms` | Ground speed | m/s | Speed over ground from the GPS RMC sentence. | Speed analysis, acceleration cross-check, performance metrics (× 1.944 for knots, × 3.6 for km/h). |
| `course_deg` | Course over ground | ° (0–360, clockwise from true north) | Direction of travel from GPS. Unreliable at very low speed. | Track direction, drift vs. heading, tack/turn detection. |
| `sats` | Satellites used | count | Number of satellites used in the fix. | Quality indicator; filter out poor fixes. |
| `hdop` | Horizontal dilution of precision | unitless (lower = better) | Geometric quality of the horizontal position (< 1 excellent, > 5 poor). | Discard or weight inaccurate positions. |
| `fix_age_ms` | Fix age | ms | Age of the GPS fix at the time of the row (row is stamped on the 100 ms tick). | Know how fresh the GPS values are; interpolate or reject stale data. |
| `ax_g` | Acceleration X (forward) | g | Mean of IMU samples over the previous 100 ms, X forward. | Surge/braking, longitudinal acceleration, shocks. |
| `ay_g` | Acceleration Y (starboard) | g | Same, Y toward starboard (right). | Lateral acceleration, cornering forces. |
| `az_g` | Acceleration Z (down) | g | Same, Z down (≈ +1 g when level and still, depending on axis map). | Vertical motion, impacts, slamming/vibration. |
| `gx_dps` | Angular rate X (roll rate) | °/s | Mean gyro rate about X. | Roll speed, heel dynamics. |
| `gy_dps` | Angular rate Y (pitch rate) | °/s | Mean gyro rate about Y. | Pitch speed, bow movement. |
| `gz_dps` | Angular rate Z (yaw rate) | °/s | Mean gyro rate about Z. | Turn rate, tack/gybe/turn detection. |
| `roll_deg` | Roll angle | ° (+ = starboard down, 2 decimals) | Tilt about the forward axis from `AttitudeFilter`, zero offset applied; instantaneous value at the tick. Empty if the IMU is invalid. | Heel/lean angle analysis. |
| `pitch_deg` | Pitch angle | ° (+ = bow up, 2 decimals) | Tilt about the lateral axis, zero offset applied; instantaneous value. Empty if the IMU is invalid. | Trim/attitude analysis, slope. |
| `heading_deg` | Heading | ° (0–360 clockwise, 1 decimal) | Direction the box points: GPS bearing (true north) while the magnetometer is disabled, magnetic north otherwise. Empty if the source is invalid (e.g. stopped). | Orientation vs. course, heading changes, wind/angle analysis. |

GPS columns: `utc_date` to `fix_age_ms`. IMU columns: `ax_g` to `gz_dps` (mean over the previous 100 ms). Attitude columns: `roll_deg` to `heading_deg` (added by [US-003](US-003-attitude-angles-in-csv.md), latest value at the tick).

## Decisions

1. **IMU at 10 Hz:** each row holds the **mean of all IMU samples received during the previous 100 ms** (IMU is still read at about 125 Hz internally). No min/max columns.
2. **Battery:** not logged in the CSV (it stays on the display only).
3. **Old files:** the former separate `imu_NNNN.csv` (125 Hz) and `gps_NNNN.csv` files are **removed**, with no debug mode.
4. **No GPS fix:** the row is still written, GPS columns empty.
5. **Row timestamp (default, not explicitly confirmed by the user):** the row is stamped with the 100 ms tick, not the GPS arrival time. GPS columns hold the latest valid fix, and `fix_age_ms` tells how old it is.

## Acceptance criteria

- [ ] One file `session_NNNN.csv` per session, and no `imu_*` / `gps_*` files.
- [ ] Row spacing is 100 ms ± 5 ms over a 1 h session (check `t_ms` deltas).
- [ ] Row count ≈ duration × 10 (no gaps, no duplicates).
- [ ] With the GPS antenna covered, rows are still written and GPS columns are empty.
- [ ] With a fix, `lat_deg`/`lon_deg`/`speed_ms` change from row to row at 10 Hz.
- [ ] File opens in a spreadsheet with the correct number of columns on every row.
- [ ] Power cut during a session loses at most about 1 s of data.

## Implementation notes

Implemented in `app/Session.*` (accumulator + 100 ms tick), `main.cpp` and `board_config.h` (`LOG_PERIOD_MS`, `GPS_STALE_MS`). Driver modules are untouched (`agents.md` §2, rule 4). If a window has no IMU sample, the previous mean is repeated. GPS columns are emptied if no GPS update arrived for `GPS_STALE_MS`.

