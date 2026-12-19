# InertialLogBox — T-Beam S3 Supreme - Prototype A

Standalone GPS (MAX-M10S) + IMU (QMI8658) logger writing to a microSD card, in a single CSV at 10 Hz. General-purpose inertial box: usable in any project that needs motion data (vehicle, sport, robotics, experiments, boat...).
**BOOT** (GPIO0): short press = Start/Stop a session; **long press (3 s) while idle = roll/pitch zero calibration** (box flat, stored persistently). OLED (single page): status, battery, GPS, latitude/longitude, roll/pitch/heading, sensor status.

> Contribution rules, hardware context and architecture: see [agents.md](agents.md).

## Requirements
- LilyGO T-Beam S3 Supreme (M10S variant), flat-top unprotected 18650 cell, FAT32 microSD card.
- PlatformIO (`pip install platformio` or the VS Code extension).

## Commands
```powershell
pio run                 # build
pio run -t upload       # upload (USB-C; BOOT + RESET if the port does not appear)
pio device monitor      # serial console, 115200
```

## Output file (at the root of the SD card)
- `session_NNNN.csv`: one row every 100 ms (10 Hz)
  `t_ms,utc_date,utc_time,lat_deg,lon_deg,alt_m,speed_ms,course_deg,sats,hdop,fix_age_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps,roll_deg,pitch_deg,heading_deg`
- IMU = mean over the previous 100 ms; GPS columns empty when there is no fix. Angles: roll (+ = starboard down), pitch (+ = bow up), heading 0–360° (**derived from the last two GPS positions**, true north, empty when stopped; magnetometer temporarily disabled via `MAG_ENABLED=false`) (sampled at each row, empty if the sensor is invalid). Specs: [US-001](specs/US-001-single-csv-10hz.md), [US-003](specs/US-003-attitude-angles-in-csv.md).

## Status
Skeleton **not validated on the hardware**: see the "To verify on the bench" checklist in [agents.md](agents.md#8-to-verify-on-the-bench-known-state-not-tested-on-hardware).
