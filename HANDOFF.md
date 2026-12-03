# Development handoff

## Verified status (2026-12-03)

The engine-room DS18B20 sensor was added in commit `969edeb`. It shares the
existing OneWire bus on GPIO 25 and publishes kelvin to
`environment.inside.engineRoom.temperature`. The existing seawater paths were
left unchanged for compatibility; see the Signal K path audit in the README.

SensESP is pinned to 3.6.0; OneWire remains at 3.0.2, and the Espressif
platform resolved to 6.13.0.
The native engine-hours and temperature suites passed (25 tests total), and
the `az-delivery-devkit-v4` firmware build succeeded.

The cleanup was committed in these changes:

- `c1546a4` Preserve saved temperature sensor mappings
- `8b1fb9e` Preserve live engine-hours count on refresh
- `b1acd51` Update SensESP dependency to 3.6.0
- `d84fe3f` Document hardware safety and verification status

The worktree was clean after these commits.

With user authorization, the firmware was uploaded to the ECU. This was a
normal PlatformIO upload, not a chip-wide erase. The generated partition table
places NVS at `0x9000` and SPIFFS at `0x3D0000`; neither partition was in the
upload write ranges. The serial monitor produced no sensor or engine-hours
readings, so live behavior and the stored engine-hours value were not verified.
The user declined another upload; do not flash again without explicit approval.

## Next steps

When the user wants to continue device verification, check the existing sensor
assignments and engine-hours value in the configuration interface, then verify
the engine-room reading and Signal K path. Do not change saved mappings or
erase flash as part of that check.
