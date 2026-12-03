# Development handoff

## Current work

The engine-room DS18B20 sensor was added in commit `969edeb`. It shares the
existing OneWire bus on GPIO 25 and publishes kelvin to
`environment.inside.engineRoom.temperature`. The existing seawater paths were
left unchanged for compatibility; see the Signal K path audit in the README.

The firmware and all device test suites built successfully on Windows. The
new sensor tests have not been executed: Windows Application Control blocked
the native test executable, and the ESP32 was not flashed for testing.

## Next steps on Linux Mint

1. Install PlatformIO and a native C++ build toolchain, then pull the latest
   `main` branch.
2. Run the native engine-hours and temperature-configuration tests:

   ```sh
   pio test -e native -f test_engine_hours -f test_temperature_manager
   ```

3. Build the firmware with `pio run`. Investigate and fix any test or build
   failures before considering the sensor work verified.
4. Only when device testing is authorized, configure serial access, flash the
   device, select the engine-room sensor's OneWire address, and verify its
   readings and Signal K path. Flashing replaces the device's current firmware.

The normal native environment defaults to the engine-hours suite, so include
the temperature-manager filter explicitly when testing the new sensor.
