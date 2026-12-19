# US-002 — Show GPS position and roll/pitch/heading on the screen

**Status:** implemented (not validated on the board). Uses the angles from [US-003](US-003-attitude-angles-in-csv.md).

## User story

As a user of the inertial box, I want to see on the OLED screen the **GPS position (latitude and longitude)** and the box's **rotation angles (roll, pitch, heading) in degrees**, so that I can check at a glance, before and during a session, that the GPS and the sensors are alive and giving plausible values.

## Why

- Quick field check without opening the CSV: fix obtained? Sensors responding? Values consistent with the box's motion?
- Helps validate the hardware on the bench (checklist in `agents.md` §8).

## Decisions

1. **"Rotation" = angles** (roll, pitch, heading) in degrees, the same values as in the CSV (US-003). Gyro rates are **not** shown.
2. **Layout:** a **single page** with everything (status, position, angles), compact font. No page switching, no extra button.
3. **Latitude/longitude format:** signed decimal degrees, as in the CSV.
4. **Source of the angles:** the latest computed value, the same one used for the CSV row.

## Requirements

| ID | Requirement |
|---|---|
| REQ-DSP-01 | The screen shows the current **latitude** and **longitude** in decimal degrees, with 6 decimals (about 0.1 m), signed (N/E positive, S/W negative). |
| REQ-DSP-02 | The screen shows **roll, pitch and heading** in degrees, with the sign conventions of US-003 (roll + = right side down, pitch + = front up, heading 0–360° magnetic north). |
| REQ-DSP-03 | Without a valid GPS fix, latitude and longitude show a placeholder (`--`), never stale or zero values. |
| REQ-DSP-04 | If the sensors needed for an angle are offline, that angle shows `--`. |
| REQ-DSP-05 | Values are shown whether or not a session is recording. |
| REQ-DSP-06 | The screen refreshes at 2 Hz at most (`DISPLAY_PERIOD_MS`, see `agents.md` §4.5). |
| REQ-DSP-07 | The `Display` module stays display-only: it receives the values through `DisplayInfo` (`types.h`) and reads no sensor. `main.cpp` fills the structure. |
| REQ-DSP-08 | The new values must not disturb logging: no extra I²C traffic beyond the existing refresh, and no impact on the 10 Hz CSV rows (US-001). |

## Open questions

None.

## Acceptance criteria

- [ ] With a fix, latitude and longitude on the screen match the values in the CSV (same decimals) within one refresh.
- [ ] Without a fix (antenna covered), the position shows `--` and the status shows no fix.
- [ ] Tilting the box sideways changes the roll, tilting it front up changes the pitch, rotating it changes the heading, with the expected signs.
- [ ] At rest and level, roll and pitch are close to 0°.
- [ ] With the IMU or magnetometer disconnected, the matching angles show `--` and the rest of the screen still works.
- [ ] Everything fits on one 128×64 page (status, lat, lon, roll, pitch, heading), readable and nothing cut off.
- [ ] The CSV keeps 10 rows/s, with no loss, while the screen is refreshing.
