# boat.engine-ecu

A comprehensive engine monitoring solution for marine vessels using ESP32 and the SensESP framework. This project monitors engine coolant, seawater intake and outlet, and engine-room temperatures, as well as engine RPM, transmitting data wirelessly to a Signal K server.

## Features

- **Temperature Monitoring**: Monitor multiple temperature points using Dallas DS18B20 OneWire sensors
  - Engine coolant temperature
  - Seawater intake temperature
  - Seawater output temperature
  - Engine-room air temperature
  - Configurable warning thresholds
- **RPM Monitoring**: Track engine revolutions per minute using digital input counter
- **Engine Hours**: Persist running time while an RPM signal is active
- **Safe Power-Down**: Save engine hours to NVS and enter deep sleep on an active-low shutdown signal
- **Signal K Integration**: Seamless integration with Signal K marine data ecosystem
- **WiFi Connectivity**: Wireless data transmission to your Signal K server
- **Web Configuration**: Easy setup through web-based configuration portal
- **Real-time Monitoring**: Continuous monitoring with configurable read intervals
- **Over-the-Air Updates**: Support for OTA firmware updates

## Hardware Requirements

### Microcontroller
- ESP32 development board (tested with AZ-Delivery DevKit v4)
- Minimum 4MB flash memory

### Sensors
- **Temperature Sensors**: Up to four Dallas DS18B20 OneWire digital temperature sensors
  - Operating range: -55°C to +125°C
  - 4.7kΩ pull-up resistor required on data line
- **RPM Sensor**: Digital sensor with pulse output (e.g., hall effect sensor, optical sensor)
- **Shutdown Signal**: Active-low 3.3V logic signal that arrives before the ESP32 supply is removed

### Connections

The firmware uses the following application pins. Pin assignments are defined
in `BoatSensorConfig` in `include/sensor_config.h`.

| ESP32 pin | Direction | Firmware mode | Internal bias | External components | Purpose |
|---|---|---|---|---|---|
| GPIO 16 | Input | Rising-edge interrupt counter | Pull-up enabled (`INPUT_PULLUP`) | Inverted, active-low RPM-PULSE from the PC817 optocoupler (JP1 pin 9) with a 10 kΩ pull-up to 3.3 V | Engine RPM pulse input |
| GPIO 21 / GPIO 22 | I2C | SDA / SCL to ADS1115 (JP1 pins 7 / 8) | Per module | Confirm I2C pull-ups | ADS1115: A0 temperature, A1 oil pressure, A2 12 V ignition reference |
| GPIO 25 | Bidirectional | OneWire bus | No internal pull-up relied upon | 4.7 kΩ pull-up from GPIO 25 to 3.3 V | Shared bus for all DS18B20 temperature sensors |
| GPIO 27 | Input | Falling-edge interrupt (`INPUT`) | None | Voltage divider connected to the upstream 5 V supply | Early power-fail and safe-shutdown request |
| 5V/VIN | Power input | Not a GPIO | N/A | Schottky isolation diode and hold-up capacitor | Supplies the ESP32 board during normal operation and shutdown |
| GND | Power/reference | N/A | N/A | Common ground for sensors, voltage divider, and supply | Electrical reference and return path |

All ESP32 GPIO signals must remain between 0 V and 3.3 V. GPIO 27 must never
be connected directly to the 5 V supply. Choose the voltage divider so its
output is safely below 3.3 V at the highest possible upstream supply voltage
and clearly above the ESP32 HIGH threshold during normal operation.

GPIO 16's internal pull-up is suitable for an open-collector or open-drain RPM
source. A push-pull source is also acceptable only when its output is 3.3 V
compatible. If the RPM cable is long or electrically noisy, use appropriate
external input protection, filtering, and preferably galvanic isolation.

Place the hold-up capacitor after an isolation diode on the ESP32 5 V supply,
and connect the voltage divider to the upstream 5 V supply. When upstream power
disappears, the divider generates a falling edge while the capacitor continues
to power the ESP32. Size the capacitor for the measured NVS write, read-back,
and deep-sleep entry time with adequate margin. Software cannot complete a flash
write after supply voltage has collapsed.

### Circuit Diagram
For detailed wiring information, see the [OneWire Temperature Example](examples/onewire_temperature/README.md).

## Software Requirements

- [PlatformIO](https://platformio.org/) (recommended) or Arduino IDE
- [Visual Studio Code](https://code.visualstudio.com/) with PlatformIO extension (recommended)

## Installation

### 1. Clone the Repository

```bash
git clone https://github.com/ihavn1/boat.engine-ecu.git
cd boat.engine-ecu
```

### 2. Open in PlatformIO

- Open Visual Studio Code
- Install the PlatformIO IDE extension if not already installed
- Open the project folder: `File -> Open Folder` and select the `boat.engine-ecu` directory

### 3. Configure Your Hardware

Edit `src/Main.cpp` to match your hardware configuration:

```cpp
// Adjust GPIO pins if needed
static constexpr uint8_t ONEWIRE_PIN = 25;
static constexpr uint8_t RPM_PIN = 16;

// Adjust read intervals (milliseconds)
static constexpr unsigned int RPM_READ_DELAY_MS = 500;
static constexpr unsigned int TEMPERATURE_READ_DELAY_MS = 2000;
```

### 4. Customize Temperature Sensors

Temperature definitions are in `src/sensor_config.cpp` and are registered by
`TemperatureSensorManager`. Each has its own OneWire address, calibration and
Signal K path settings in the web interface. The engine-room sensor uses the
same GPIO 25 bus and read interval as the existing sensors.

### 5. Build and Upload

Using PlatformIO:
1. Connect your ESP32 via USB
2. Click the "Upload" button (→) in the PlatformIO toolbar
3. Or use the command palette: `PlatformIO: Upload`

Using command line:
```bash
pio run --target upload
```

## Configuration

### First-Time Setup

1. Before building, copy `src/secrets.example.h` to `src/secrets.h` and set the WiFi client (`WIFI_SSID`, `WIFI_PASSWORD`), web admin (`ADMIN_USER`, `ADMIN_PASS`), access point (`AP_SSID`, `AP_PASSWORD`), and OTA (`OTA_PASSWORD`) settings. The local file is ignored by Git. Replace the example passwords and use an AP password of at least 8 characters.
2. Upload the firmware. With no saved WiFi settings, it connects to the configured WiFi and starts the access point named by `AP_SSID` (the example is **engine-ecu**).
3. If needed, connect to that access point using `AP_PASSWORD` and open `http://192.168.4.1` to configure the device. Signal K is discovered by mDNS unless configured in the web interface.
4. When accessing the web interface through the client network, use the configured web admin credentials.

SensESP also uses `AP_SSID` as the default hostname. It applies the WiFi and
hostname defaults only when no corresponding saved settings exist; a saved
hostname can also override the default AP name. The admin credentials initialize
HTTP authentication only when no HTTP configuration is saved. Saved settings
take precedence and reflashing
does not erase them; manage existing settings in the web interface. SensESP does
not require web authentication when accessing the interface through the access
point, so protect the AP password. OTA uses `OTA_PASSWORD`.
SensESP's HTTP digest credentials depend on the hostname; after changing the
hostname, use the access point to update the web admin password if network
login no longer works.

### Signal K Server Authorization

1. The device will automatically discover your Signal K server via mDNS
2. Log in to your Signal K server admin interface
3. Navigate to "Security" -> "Access Requests"
4. Approve the pending request from your device
5. Ensure "Read/Write" permissions are granted

### Sensor Mapping

Before erasing flash or migrating firmware, securely record each sensor's
physical location, OneWire address, calibration and Signal K path from the
configuration interface. Also record the engine-hours value. Flash erasure
removes both the sensor settings and the NVS engine-hours counter; the displayed
engine-hours value is rounded to 0.01 hours and is not a full-resolution
backup. Record network credentials separately in a secure location, not in Git.

At startup the firmware mounts SPIFFS without formatting. If that fails, it
formats only when the entire SPIFFS partition reads as erased (all `0xff`).
A missing, unreadable or nonblank partition stops startup without formatting:
sensor readings, RPM and engine-hours tracking are then unavailable, although
the stored NVS engine-hours value is not intentionally erased. Check the
serial log and recover the data before taking any destructive action.
Formatting an erased partition can be interrupted; an interrupted format may
require manual recovery. SensESP's explicit factory reset still formats SPIFFS.
This startup protection depends on the current Arduino SPIFFS implementation
returning successfully when SensESP mounts an already-mounted filesystem;
recheck that behavior when updating the framework or SensESP. Device behavior
has not yet been verified.

If using multiple temperature sensors:

1. Navigate to the device's web interface (use its IP address or hostname)
2. Go to the configuration page
3. Identify each sensor by warming it and observing which reading increases
4. Adjust the OneWire addresses in the configuration to match your physical setup

The firmware initializes saved addresses before allocating unconfigured sensors.
When it assigns a newly discovered address automatically, it saves the
assignment and logs it. Automatic assignment cannot identify the sensor's
physical location: verify it before relying on the published reading. An
invalid saved address is reported and is not automatically replaced.

Connect the engine-room DS18B20 to the same data, 3.3 V and ground lines as
the other sensors, with the shared 4.7 kΩ data-line pull-up. Select its address
under **Engine Room Temperature** and verify that each configured sensor has a
distinct address. Sensors are discovered at startup; restart the controller
after connecting one that was missing at boot.

### Engine Hours

The current total can be initialized in 0.01 h units from the **Engine Hours**
card in the SensESP configuration web interface. Internally and in NVS, elapsed
time is retained in milliseconds so repeated shutdowns do not discard partial
hundredths of an hour. During operation, time accumulates whenever the measured
RPM frequency is a finite value greater than zero.

Signal K receives `propulsion.main.runTime` in seconds, as required by the
Signal K specification. The published value changes in 0.1 h increments, so it
is always a multiple of 360 seconds.

The GPIO 27 falling edge wakes a pre-created high-priority shutdown task. The
GPIO uses `INPUT`, not `INPUT_PULLUP`, because the voltage divider already
defines both logic levels. The task then performs this sequence:

1. Stop Wi-Fi to reduce current draw. Bluetooth is not enabled by this firmware.
2. Snapshot the current engine time in milliseconds.
3. Write the value to ESP32 NVS.
4. Read the value back and compare it with the snapshot.
5. Enter deep sleep only after successful verification.

If writing fails, the firmware remains awake and retries while power is
available. No deep-sleep wake source is configured; the next complete power
cycle starts the ESP32 normally. An unannounced power loss can lose the running
time accumulated since the previous successful save.

## Signal K Paths

The controller reports data to the following Signal K paths:

### Engine Data
- `propulsion.main.coolantTemperature` - Engine coolant temperature (K)
- `propulsion.main.seaWaterInTemperature` - Seawater intake temperature (K)
- `propulsion.main.seaWaterOutTemperature` - Seawater output temperature (K)
- `propulsion.main.revolutions` - Engine RPM (rev/s)
- `propulsion.main.runTime` - Total engine running time (s), published in 360 s increments

### Environment Data
- `environment.inside.engineRoom.temperature` - Engine-room air temperature (K)

The coolant, revolutions, runtime and engine-room temperature paths use
standard Signal K schema fields. The seawater inlet and outlet paths above are
project-specific and remain unchanged for compatibility. The standard
`environment.water.temperature` describes surrounding water; use it for the
inlet only if the sensor placement measures that temperature. It does not
describe heated outlet water.

### System Data
- `sensors.sensesp.systemhz` - System update frequency
- `sensors.sensesp.uptime` - Device uptime
- `sensors.sensesp.freemem` - Free memory
- `sensors.sensesp.ipaddr` - IP address
- `sensors.sensesp.wifisignal` - WiFi signal strength

These system paths are provided by SensESP and are implementation-specific.
See the Signal K [environment](https://github.com/SignalK/specification/blob/master/schemas/groups/environment.json)
and [propulsion](https://github.com/SignalK/specification/blob/master/schemas/groups/propulsion.json)
schemas for standard fields and units.

## Project Structure

```
boat.engine-ecu/
├── src/
│   ├── Main.cpp              # Main application code
│   ├── onewire_helper.cpp    # OneWire sensor helper functions
│   └── onewire_helper.h      # OneWire sensor helper header
├── include/
│   └── onewire_helper.h      # Public header files
├── lib/                      # Private libraries
├── examples/
│   └── onewire_temperature/  # Example documentation and images
├── ci/                       # Continuous Integration files
├── test/                     # Unit tests
├── platformio.ini            # PlatformIO configuration
├── library.json              # Library metadata
├── LICENSE                   # Apache 2.0 License
└── README.md                 # This file
```

## Dependencies

This project uses the following libraries (automatically managed by PlatformIO):

- **SensESP** (3.6.0) - Universal Signal K sensor framework
- **SensESP OneWire** (3.0.2) - OneWire sensor integration

Runtime dependency versions are pinned exactly in `platformio.ini` so every
firmware environment resolves the same tested versions.
- **ESP32 Arduino Core** (^6.9.0) - ESP32 Arduino framework

## Monitoring and Debugging

### Serial Monitor

View real-time logs:
```bash
pio device monitor
```

Or use the PlatformIO "Monitor" button in VS Code.

### Common Log Messages

```
(I) (DallasTemperatureSensors) Found OneWire sensor 10:d0:87:92:01:08:00:9e
(I) Connected to wifi, SSID: YourNetwork
(I) IP address of Device: 192.168.1.100
(I) SignalK server has been found at address 192.168.1.50:3000
```

## Troubleshooting

### Device Not Creating Access Point
- Ensure the device is powered correctly (5V)
- Press and hold the boot button during power-up to force AP mode
- Check serial monitor for error messages

### Cannot Connect to WiFi
- Verify WiFi credentials are correct
- Ensure your WiFi network is 2.4GHz (ESP32 doesn't support 5GHz)
- Check that WiFi signal strength is adequate

### Sensors Not Detected
- Verify OneWire sensor connections (VCC, GND, Data)
- Check that 4.7kΩ pull-up resistor is installed on data line
- Maximum recommended wire length is 10 meters

### No Data in Signal K
- Verify Signal K server is running
- Check that access request has been approved
- Ensure correct Signal K paths are configured
- Review device logs for connection errors

### RPM Reading Incorrect
- Calibrate the frequency multiplier in the web configuration
- Verify RPM sensor is triggering correctly
- Check that INPUT_PULLUP is appropriate for your sensor type

## Development

### Engine Hours Tests

Run the portable domain tests:

```bash
pio test -e native -f test_engine_hours
```

Run the coverage build and enforce 100% line and branch coverage for the new
hardware-independent engine-hours and shutdown logic:

```bash
pio test -e native-coverage -f test_engine_hours
python -m gcovr --root . --object-directory .pio/build/native-coverage --filter "src/(engine_hours_counter|shutdown_coordinator)\\.cpp" --txt-metric branch --fail-under-line 100 --fail-under-branch 100
```

### Building for Different Boards

Edit `platformio.ini` to change the target board:

```ini
[env:your-board]
extends = pioarduino, common
board = your-board-name
upload_protocol = esptool
```

### Custom Builds

For continuous integration testing, see files in the `ci/` directory.

## Contributing

Contributions are welcome! Please feel free to submit a Pull Request.

1. Fork the repository
2. Create your feature branch (`git checkout -b feature/amazing-feature`)
3. Commit your changes (`git commit -m 'Add some amazing feature'`)
4. Push to the branch (`git push origin feature/amazing-feature`)
5. Open a Pull Request

## License

This project is licensed under the Apache License 2.0 - see the [LICENSE](LICENSE) file for details.

## Acknowledgments

- Built on the excellent [SensESP](https://github.com/SignalK/SensESP) framework
- Integrates with [Signal K](https://signalk.org/), the open-source marine data standard
- Thanks to the ESP32 and Arduino communities

## Support

- **Issues**: Report bugs or request features via [GitHub Issues](https://github.com/ihavn1/boat.engine-ecu/issues)
- **Documentation**: See the [examples](examples/) directory for detailed guides
- **Signal K**: Visit [Signal K documentation](https://signalk.org/) for more information

## Version History

- **3.0.2** - Current release
  - Updated dependencies
  - Improved documentation
  - Enhanced configuration options

---

**Note**: This project is designed for marine engine monitoring. Always use appropriate marine-grade components and follow safe installation practices when installing electronics on your vessel.
