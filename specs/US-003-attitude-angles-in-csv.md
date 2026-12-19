# US-003 — Roll, pitch and heading angles in the CSV

**Status:** implemented (not validated on the board). Roll/pitch from IMU fusion. **Heading currently comes from GPS** (magnetometer temporarily disabled, see Decisions 1 and 5).

## User story

As a user of the inertial box, I want each CSV row to contain the box's **roll, pitch and heading in degrees**, in addition to the GPS data, so that I can analyse tilt and motion directly without processing raw accelerometer and gyro values.

## Why

- Roll and pitch (tilt) are the most commonly needed derived quantities. Raw `ax..gz` values are hard to read directly.
- Heading shows the box's orientation even when the GPS course is unreliable (very low speed, stops, turns on the spot).

## Technical constraint

- **Roll and pitch** come from accelerometer + gyro fusion. On a moving platform the accelerometer also sees lateral accelerations in turns and vibration, so a plain accelerometer angle is not enough: a fusion filter (e.g. complementary or Madgwick) is needed.
- **Heading** with accelerometer + gyro only is a gyro integration that drifts. A real heading needs the **magnetometer** (QMC6310, driver `mag/MagQmc6310.*` already in place, field not logged yet, see `agents.md` §4.7).

## Decisions

1. **Heading source (current, user decision):** the magnetometer is **temporarily disabled** (`MAG_ENABLED=false` in `board_config.h`); the heading is deduced from the **last two GPS positions**. The magnetometer driver and fusion code are kept for a later re-activation (it also needs a hard-iron calibration, not specified yet).
2. **Heading reference:** with the GPS source, **true north** (bearing over ground). With the magnetometer, magnetic north (no declination).
3. **Raw columns:** `ax_g..gz_dps` are **kept** in the CSV; the 3 angles are added.
4. **Display:** the angles (roll, pitch, heading) are shown on the screen instead of gyro rates (see [US-002](US-002-display-position-rotation.md)).

5. **GPS heading algorithm (default values, not explicitly confirmed by the user):** the bearing is computed between the previous anchor position and the new one once they are at least `GPS_HDG_MIN_DIST_M` (3 m) apart (two positions 100 ms apart would only give GPS noise), then the new position becomes the anchor. No heading below `GPS_HDG_MIN_SPEED_MS` (0.5 m/s, about 1 kn). A computed heading is held for `GPS_HDG_HOLD_MS` (5 s), then the column is empty. It is a track over ground: it differs from the real boat heading when the platform drifts sideways (slip, leeway, current), and it is not available when stopped, which is exactly where the magnetometer would help. The `course_deg` column (RMC course) is already in the CSV and is similar.

## Requirements

| ID | Requirement |
|---|---|
| REQ-ATT-01 | Each CSV row contains `roll_deg`, `pitch_deg` and `heading_deg`, added after `gz_dps`. |
| REQ-ATT-02 | Angles are in degrees. Roll: positive when the starboard side is down. Pitch: positive when the bow is up. Heading: 0–360°, clockwise, 0 = true north (GPS source) or magnetic north (magnetometer source). |
| REQ-ATT-03 | The angles are computed at the IMU rate (~125 Hz). The row holds the value **at the 100 ms tick**, not a mean (a mean of headings is wrong around 0/360°). |
| REQ-ATT-04 | If the sensors needed are offline, the angle columns are **empty**; the row is still written (as in US-001). |
| REQ-ATT-05 | The fusion is a pure computation module with no hardware dependency (input and output are `types.h` structures). No driver depends on another driver (`agents.md` §2). |
| REQ-ATT-06 | Angles follow the body frame of `agents.md` §3 (X forward, Y starboard, Z down), after `IMU_AXIS_MAP` and `MAG_AXIS_MAP`. |
| REQ-ATT-07 | (Only when the magnetometer is enabled.) Heading needs a hard/soft-iron calibration of the magnetometer in the final enclosure. Until it is done, the heading is flagged as unreliable (`?` on screen). |
| REQ-ATT-09 | With `MAG_ENABLED=false`, the heading is the bearing between two GPS positions (Decision 5). It is empty without a fresh fix, when stopped, or if no heading was computed for 5 s. It needs no calibration (no `?` on screen). |
| REQ-ATT-08 | Zero calibration: a long press (about 3 s) on the Start/Stop button while idle measures the roll/pitch offset (box flat) and stores it in non-volatile memory; it is applied to all later angles (CSV and screen). The screen confirms it. |

## Open questions

None. Decision (confirmed by the user): the zero is triggered by a **long press on BOOT (about 3 s) while no session is recording**; a short press keeps its Start/Stop role. The zero is refused (`ZERO ERR`) if the attitude is invalid, the box is moving or tilted by more than `ATT_ZERO_MAX_DEG`. The final waterproof enclosure will get an external button wired in parallel with BOOT (pin to confirm with the user, `agents.md` §4.6).

## Acceptance criteria

- [ ] Header and every row contain the 3 new columns, with the right column count.
- [ ] Box tilted by a known angle (e.g. 30° measured with a phone or protractor): roll and pitch within ±2°.
- [ ] Roll and pitch signs match REQ-ATT-02 (starboard down = positive, bow up = positive).
- [ ] Roll stays correct (±3°) during a turn or on moving water (not fooled by lateral acceleration).
- [ ] Heading matches the direction of travel (GPS source) within ±10° when moving in a straight line at more than 1 kn; empty when stopped. With the magnetometer re-enabled: matches a reference compass within ±5° on the bench, after calibration.
- [ ] No jump at the 0/360° heading wrap-around.
- [ ] Rows stay at 100 ms ± 5 ms with the fusion running.
- [ ] With the magnetometer or IMU disconnected, the matching columns are empty and logging continues.
- [ ] Long press while idle with the box level: roll and pitch read 0° afterwards, also after a power cycle. A short press still starts/stops a session.

## Impact on other specs and code

- **US-001** (implemented) changes: new CSV columns, so §5 of `agents.md`, the README, the spec and the header in `app/Session.cpp` must be updated together once this story is approved.
- The fusion goes in a new hardware-free module (e.g. `src/common/` or `src/app/`), assembled in `main.cpp` / `app/Session.*`.
- A calibration routine for the magnetometer is needed (separate task, to be specified).
