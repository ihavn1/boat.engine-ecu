# Terminal visibility

Prefer running builds, uploads, tests, and other commands in the visible VS Code
integrated terminal or an appropriate VS Code task so the user can follow their
output, when the available tools support it.

# Hardware and credentials

- Get explicit user approval before uploading firmware. Get separate approval
  before erasing flash or changing the partition layout. Preserve the engine
  hours in NVS and sensor configuration in SPIFFS; verify the partition layout
  before any operation that could affect stored data.
- Never print, expose, or commit `src/secrets.h` or its credential values. Use
  `src/secrets.example.h` for documentation and CI examples.
- Before hardware testing, run the native engine-hours and temperature tests:
  `pio test -e native -f test_engine_hours -f test_temperature_manager`, then
  build with `pio run -e az-delivery-devkit-v4`.
- PlatformIO's serial monitor needs an interactive terminal. Do not pipe its
  stdin; filter or redact output before sharing it.
