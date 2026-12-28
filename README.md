# ESP-01 Relay Timer

![Technical overview: ESP-01 Relay Timer](readme-assets/overview.svg)

**Configurable on/off cycling · EEPROM persistence**

A focused ESP8266 ESP-01 timing exercise that exposes on/off durations through a local access-point dashboard. Useful as a compact example of state transitions and persistent configuration.

[**Open the interactive browser preview →**](https://boodybo.github.io/esp8266-relay-timer/) · [Preview source](docs/index.html)

> [!NOTE]
> **Browser preview only.** It does not communicate with physical hardware.

## 01 · System flow

A millis-based loop evaluates elapsed phase duration and changes the relay's logical ON/OFF state. Local web config and EEPROM support reuse of settings.

```mermaid
flowchart TD
    A["Local interval / force settings"]:::input
    B["EEPROM duration settings"]:::data
    C["Current phase and start time"]:::logic
    D{"Elapsed phase duration reached?"}:::logic
    E["Switch ON to OFF or OFF to ON"]:::logic
    F["GPIO2 relay output"]:::output
    G["Local status dashboard"]:::output
    H["Keep current phase"]:::guard
    A --> B
    B --> C
    C --> D
    D -->|Yes| E
    D -->|No| H
    E --> F
    H --> F
    E --> G
    G --> A
    E --> C
    classDef input fill:#123E43,stroke:#2DD4BF,color:#E6FFFB,stroke-width:2px
    classDef logic fill:#173C62,stroke:#60A5FA,color:#EFF6FF,stroke-width:2px
    classDef data fill:#553E20,stroke:#F59E0B,color:#FFF7DB,stroke-width:2px
    classDef output fill:#184A36,stroke:#4ADE80,color:#ECFDF5,stroke-width:2px
    classDef guard fill:#334155,stroke:#94A3B8,color:#F1F5F9,stroke-width:2px
```

**Color key:** Teal = input · Blue = processing · Amber = settings/storage · Green = output · Slate = constraints

**Source files**

- [`ESP01_RelayTimer/ESP01_RelayTimer.ino`](ESP01_RelayTimer/ESP01_RelayTimer.ino)

## 02 · What this project demonstrates

- Timed ON and OFF phases with adjustable intervals.
- Force-on control and status reporting.
- EEPROM-backed settings.
- Local network UI without a cloud dependency.

## 03 · Scope and hardware requirements

ESP8266 ESP-01 timing prototype with GPIO2 active-low output, adjustable on/off intervals, EEPROM persistence and local AP settings/status controls. The default interval is one minute on and 120 minutes off. Test with a disconnected or safe low-voltage indicator only. Relay operation at boot must be independently verified. Do not use with mains equipment or unattended critical loads.

## 04 · Build and run
Open "ESP01_RelayTimer/ESP01_RelayTimer.ino" using Arduino IDE with board FQBN "esp8266:esp8266:generic". Install the required libraries and select the appropriate hardware board. Change the demonstration SoftAP password before any device use. Firmware hosts a local dashboard; no public cloud service is implied. No physical-device test was performed for this release-preparation copy.

## 05 · Build verification
PASS: Arduino CLI, ESP8266 Arduino core 3.1.2, board FQBN esp8266:esp8266:generic. Flash code 286,600 bytes (27%); global/static RAM 28,952 bytes (36%); instruction RAM 60,375 bytes (92%, including cache reservation). No hardware flashing or physical relay tests were performed. Check GPIO2 boot behavior and isolation on your own safe low-voltage test bench.

## 06 · Browser demonstration

Offline browser simulation extracted from embedded dashboard; on/off timer, interval settings and force-on operate on local variables only. JavaScript syntax, ranges, phase/cycle and route logic passed. It cannot control a physical relay or connect to devices.
