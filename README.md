# ESP-01 Relay Timer

**Configurable on/off cycling · EEPROM persistence**

A focused ESP8266 ESP-01 timing exercise that exposes on/off durations through a local access-point dashboard. Useful as a compact example of state transitions and persistent configuration.

[**Open the interactive browser preview →**](https://boodybo.github.io/esp8266-relay-timer/) · [Preview source](docs/index.html)

> **Browser preview only.** It does not communicate with physical hardware.

## What this project demonstrates

- Timed ON and OFF phases with adjustable intervals.
- Force-on control and status reporting.
- EEPROM-backed settings.
- Local network UI without a cloud dependency.

## Firmware overview

```text
Timer phase + saved settings → relay state
                  ↑                   ↓
             EEPROM ← local settings/status
```

- [`ESP01_RelayTimer/ESP01_RelayTimer.ino`](ESP01_RelayTimer/ESP01_RelayTimer.ino)

## Scope and hardware requirements

ESP8266 ESP-01 timing prototype with GPIO2 active-low output, adjustable on/off intervals, EEPROM persistence and local AP settings/status controls. The default interval is one minute on and 120 minutes off. Test with a disconnected or safe low-voltage indicator only. Relay operation at boot must be independently verified. Do not use with mains equipment or unattended critical loads.

## Build and run
Open "ESP01_RelayTimer/ESP01_RelayTimer.ino" using Arduino IDE with board FQBN "esp8266:esp8266:generic". Install the required libraries and select the appropriate hardware board. Change the demonstration SoftAP password before any device use. Firmware hosts a local dashboard; no public cloud service is implied. No physical-device test was performed for this release-preparation copy.

## Build verification
PASS: Arduino CLI, ESP8266 Arduino core 3.1.2, board FQBN esp8266:esp8266:generic. Flash code 286,600 bytes (27%); global/static RAM 28,952 bytes (36%); instruction RAM 60,375 bytes (92%, including cache reservation). No hardware flashing or physical relay tests were performed. Check GPIO2 boot behavior and isolation on your own safe low-voltage test bench.

## Browser demonstration

Offline browser simulation extracted from embedded dashboard; on/off timer, interval settings and force-on operate on local variables only. JavaScript syntax, ranges, phase/cycle and route logic passed. It cannot control a physical relay or connect to devices.
