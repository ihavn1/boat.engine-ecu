# KAMD42B sender monitoring plan

## Goal and boundaries

Add ADS1115 monitoring of the existing Volvo Penta 827151 temperature and
866835 oil-pressure sender circuits in parallel with the original 12 V
instruments. Keep the existing gauges and alarms independent and authoritative,
and keep the DS18B20 coolant reading as a separate, unchanged measurement.
The new readings and Signal K alarms are advisory only, with the feature and
alarms disabled by default.

The original instruments alone are not an independent calibration reference.
Do not publish calibrated temperature or pressure, or enable their alarms,
until independently referenced calibration and validation have succeeded.
Raw conditioned voltages may be exposed only as clearly labeled diagnostics.

Separate calibration entries are available in the SensESP configuration page.
They do not read the ADS1115, publish sender measurements or enable alarms.
Each entry provides six pairs of numeric fields. Set the point count to zero
to clear a curve, or to at least two and fill the corresponding fields in
increasing voltage order; remaining fields are ignored. Enter pressure in psi
and temperature in degrees Celsius; values are stored internally in pascals
and kelvin. Larger existing curves
remain editable, up to the calibration engine's 32-point limit. Six points are
an initial allowance, not proof of calibration accuracy. The numeric editor and
its persistence still require on-device verification.

## Proposed two-channel interface

- Tap each sender wire in parallel without interrupting the original gauge
  circuit. Use a separate high-impedance divider, protection and buffer for
  each sender: oil pressure on ADS1115 A0 and temperature on A1.
- The same interface topology is proposed for both channels, but their sender
  voltage ranges, loading and reference grounds must each be verified. Power
  the ADC and compatible I2C pull-ups at 3.3 V; do not connect either sender
  directly to an ADC input.
- A 1 MOhm / 220 kOhm divider per channel is a bench-design example only,
  not an approved component selection. Protection, filtering, buffer choice,
  resistor ratings and powered-off/backfeed behavior remain to be designed
  and validated against measured voltages and transients.
- Firmware must treat A0 and A1 independently, including per-channel scaling,
  validity and calibration. The ADC reports conditioned voltage, not sender
  pressure or temperature. Do not assume the divider example is installed or
  that both channels have identical verified scale factors.
- Provide separate SensESP web configuration entries for oil-pressure and
  temperature calibration, with independently referenced voltage/value
  calibration points and clear units. Expose live conditioned voltage as a
  diagnostic when available, and validate calibration entries before saving.
  A configured curve does not establish independent validation or enable
  calibrated readings or alarms by itself.
- Preserve the existing DS18B20 coolant output. The new sender temperature
  must have its own calibration and distinct output; the pressure channel
  must also have its own independently validated calibration.

## Todos

1. **Characterize the existing circuits.** Obtain the actual wiring diagram,
   gauge configurations and sender specifications where available. Characterize
   both sender terminal voltages, supply/reference behavior, loading and
   waveform over the operating range and in relevant powered/off and fault
   states, using suitable equipment and safe procedures. Establish measurement
   uncertainty and identify available independent temperature and pressure
   references. Do not infer voltage-to-reading curves from part numbers or
   gauge scale alone.
2. **Design and review the interface.** Specify the ADS1115 module, 3.3 V
   supply and I2C pull-ups, address and free ESP32 pins after checking board
   constraints. Develop a high-input-impedance, independently protected tap
   and appropriate buffering/filtering for each gauge circuit, including
   automotive/marine transients, reverse polarity, ground offsets, powered-off
   or disconnected ECU, and ADC-side faults. Address backfeeding and input
   rail limits in every operating state; the ADS1115 programmable range does
   not permit inputs above its supply rails. Size components only after
   characterization. Obtain competent electrical review before connection.
3. **Bench-test non-interference.** Reproduce both gauge/sender circuits and
   test across their operating range with the interface disconnected, powered,
   unpowered, and under specified interface-side open/short and supply-fault
   conditions. Define the fault boundary explicitly: no passive tap can
   guarantee a normal gauge if its original sender wire is directly shorted.
   The measured gauge change must be at most 1% of full scale, including
   measurement uncertainty; if uncertainty prevents establishing this, stop.
   Verify input protection and non-backfeeding with appropriately rated test
   equipment, then correct the design and repeat if any criterion fails.
4. **Implement independent acquisition and calibration.** Add a disabled-by-default
   ADS1115 integration using a compatible existing or suitably maintained
   dependency, without changing the existing sensor mappings, paths, NVS
   engine-hours logic or partition layout. Set up bounded, nonblocking sampling
   and clear error/status reporting for missing ADC, bus errors, stale samples
   and invalid or out-of-range voltages. Do not assume every sender open/short
   is distinguishable from a valid reading; document detectable faults and
   report ambiguous states as unknown. Implement validated, configurable
   voltage-to-value calibration based on independently referenced measurements
   and measured supply behavior; support nonlinear curves where required.
   Consider the existing SensESP CurveInterpolator and configuration UI, but
   verify their validation and out-of-range behavior against these requirements.
   Suppress engineering values when calibration or input validity is missing.
5. **Publish measurements and advisory alarms.** Publish oil pressure in Pa at
   a verified standard Signal K propulsion path and publish the new coolant
   temperature in K at a separate, clearly identified path, without colliding
   with the existing `propulsion.main.coolantTemperature` source. Provide
   operator-configurable high-temperature and low-pressure advisory thresholds
   with appropriate hysteresis and persistence, disabled until calibrated and
   explicitly enabled. Evaluate low oil pressure only when running is
   confirmed; report unknown when RPM or sensor data is unavailable rather
   than reporting a normal or safe state. Preserve the independent VP alarms.
6. **Test and document.** Add focused native tests for calibration boundaries,
   interpolation, invalid configuration, invalid/stale data, ADC failures,
   alarm transitions, hysteresis and RPM unknown/stopped behavior. Test the disabled and
   ADC-absent cases and confirm existing configuration and engine-hours
   behavior remain intact. Run the existing native engine-hours and
   temperature tests and an ESP32 firmware build, plus new targeted tests.
   Document the reviewed circuit, voltage limits, wiring and fault boundaries,
   calibration procedure, paths, alarm limitations and commissioning checks.
7. **Commission only with explicit approval.** After bench and independent
   calibration pass, obtain separate approval for firmware upload and safe
   on-boat testing; preserve NVS and SPIFFS, verify partition layout, and
   avoid erasing flash or changing partitions without separate approval.
   Compare both original gauges and independent references before and after
   connection across safe operating points and powered/unpowered states.
   Verify new values and alarms without disabling the original instruments.

## Considerations

- The exact analog network, alarm thresholds, accuracy targets, calibration
  curves, I2C pins, and separate temperature path remain contingent on measured
  hardware and the applicable Signal K schema. They must not be guessed.
- Require verified reference instruments before commissioning calibrated
  outputs or alarms. The existing gauges are useful for non-interference
  comparisons but are not independent measurement standards.
- Supplied module overview:
  [ADS1115 module datasheet](docs/hardware/ads1115-module-datasheet.pdf).
- Reference: [TI ADS1115 documentation](https://www.ti.com/product/ADS1115).
