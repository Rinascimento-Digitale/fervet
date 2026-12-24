# Fervet System Architecture

## Overview

Fervet is a local-first, open-hardware modulating boiler controller designed as part of the **Limen** home-retrofit family. A single compact `46 × 30 mm` PCB interfaces with condensing and traditional gas boilers over their low-voltage 2-wire digital room-controller bus (**OpenTherm**, **Vaillant eBus**, or **Bosch/Buderus EMS**), exposing standardized telemetry and modulation control locally and optionally through a self-hostable cloud relay.

```text
+-----------------------------------+       Galvanic Isolation       +----------------------------------+
|  Boiler Digital Control Bus       |         (> 2.5 kVrms)          |  Fervet v1 (ESP32-C6-MINI-1-N4)  |
|  - OpenTherm (2-wire Manchester)  | <====>  MB6S + SMBJ36CA  <===> |  - BoilerController + OT Codec   |
|  - Vaillant eBus (2400 8N1)       |         EL817C TX / RX         |  - Local HTTP API (/api/v1/*)    |
|  - Bosch/Buderus EMS (9600 8N1)   |         Q1/Q2 Modulator        |  - mDNS (_fervet._tcp.local.)    |
|  - THERM_A / THERM_B Passthrough  |                                |  - Optional WSS TLS 1.3 Uplink   |
+-----------------------------------+                                +----------------+-----------------+
                                                                                      |
                                                     +--------------------------------+--------------------------------+
                                                     |                                                                 |
                                                     v                                                                 v
                                       +---------------------------+                                     +---------------------------+
                                       |  Home Assistant (Local)   |                                     |  Fervet Cloud (Go 1.24)   |
                                       |  - mDNS auto-discovery    |                                     |  - Outbound WSS over 443  |
                                       |  - Climate / Sensor /     |                                     |  - Embedded Mobile PWA    |
                                       |    BinarySensor / Number  |                                     |  - Docker Compose ready   |
                                       +---------------------------+                                     +---------------------------+
```

## Three Operating Modes

1. **Local / Home Assistant Only**: Fervet joins the home Wi-Fi network, advertises `_fervet._tcp.local.` via mDNS, and serves `/api/v1/info`, `/api/v1/state`, and `/api/v1/command` over local HTTP. Zero external cloud dependency.
2. **Autonomous Open-Source Cloud**: Fervet opens an outbound TLS WebSocket (`wss://<host>/ws/device?id=...&token=...`) on port 443 to either a self-hosted `fervet-cloud` container or a community instance. No port forwarding or VPN required.
3. **Hybrid**: Both local HTTP (for Home Assistant) and outbound WSS (for remote mobile PWA access) run simultaneously with state synchronization.

## Firmware Architecture

- **`BoilerController` (`firmware/lib/fervet_boiler/`)**: Pure C++17 portable library with zero Arduino/ESP-IDF dependencies so every protocol codec and safety invariant is unit-tested natively (`pio test -e native`).
  - **OpenTherm 32-bit Codec**: Encodes and decodes 32-bit OpenTherm frames with even parity validation, `MsgType` (Read-Data, Write-Data, Read-Ack, Write-Ack, etc.), `DataID`, and `f8.8` signed fixed-point temperature conversion.
  - **Multi-Protocol Profiles**: Runtime-selectable `opentherm`, `ebus`, `ems`, and `demo` profiles.
  - **Safety Clamps**: Enforces central heating flow setpoint bounds (`25.0–75.0 °C`), domestic hot water setpoint bounds (`35.0–60.0 °C`), anti-freeze minimum floor (`5.0 °C` room / `25.0 °C` flow), and maximum flow temperature ceiling (`75.0 °C`).
- **Radio Policy**: `ESP32-C6-MINI-1-N4` runs Wi-Fi only; Bluetooth is explicitly stopped at boot (`btStop()`).

## Local HTTP API Contract

| Endpoint | Method | Description |
|---|---|---|
| `/api/v1/info` | `GET` | Returns `device_id`, `firmware`, `driver`, `protocol` for mDNS onboarding |
| `/api/v1/state` | `GET` | Returns normalized boiler telemetry (CH/DHW enable, setpoints, flow/return/DHW temps, modulation %, flame, pressure bar, fault code) |
| `/api/v1/command` | `POST` | Applies JSON commands (`ch_enabled`, `dhw_enabled`, `ch_setpoint_c`, `dhw_setpoint_c`, `max_flow_temp_c`, `driver`) and returns updated state |
