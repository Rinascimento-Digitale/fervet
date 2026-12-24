# Fervet

**Open-hardware, local-first Wi-Fi modulating boiler controller for OpenTherm, Vaillant eBus, and Bosch/Buderus EMS.**

Part of the **Limen** home-retrofit family under Rinascimento Digitale, Fervet (*ferveo* · boils/heats) replaces proprietary, cloud-locked room thermostats and vendor gateways with **one compact, galvanically isolated PCB** (`46 × 30 mm`), runtime-selectable boiler bus profiles (`opentherm`, `ebus`, `ems`, `demo`), and passive thermostat passthrough (`THERM_A / THERM_B`).

Each Fervet board works in **three modes** out of the box:
1. **Local / Home Assistant** — Zero cloud, zero MQTT broker required. Discovered automatically via mDNS (`_fervet._tcp.local.`).
2. **Autonomous Open-Source Cloud** — Connects directly over TLS (port 443) to your own self-hosted `docker compose` instance or a community Fervet Cloud. Ideal for homes without a local server.
3. **Hybrid** — Instant local LAN control for Home Assistant + remote access at the same time.

> **Boiler Safety Notice:** Fervet **never** bypasses, disables, or alters any boiler physical safety device (high-limit over-temperature thermostat, water pressure switch, flue gas sensor, ionization flame supervision, or gas valve interlock). Fervet communicates strictly over the boiler's low-voltage digital room-controller bus (OpenTherm / eBus / EMS) with galvanic isolation and enforces software setpoint clamps (`25.0–75.0 °C` central heating flow, `35.0–60.0 °C` domestic hot water) plus anti-freeze and max-temperature safety bounds. Always isolate AC mains power at the breaker before opening the boiler terminal compartment.

> **Disclaimer:** Fervet is an independent open-hardware project and is not affiliated with, endorsed by, or manufactured by OpenTherm Association, Vaillant, Bosch Thermotechnik, Buderus, Junkers, Baxi, Immergas, Ariston, Ferroli, or any other boiler manufacturer. Brand names are used solely to indicate compatibility.

## Repository Layout

- [`hardware/`](hardware/) — Prototype BOM, universal isolated ESP32-C6 PCB v1 specifications (`46 × 30 mm`), schematic notes, JLCPCB BOM, and watertight 3D-printable enclosure (`50 × 34 × 14 mm`).
- [`firmware/`](firmware/) — Modular C++17 firmware (`BoilerController` + OpenTherm 32-bit frame encoder/decoder with even parity and `f8.8` fixed-point codec, `opentherm`/`ebus`/`ems`/`demo` profiles, safety clamps, and native Unity unit tests).
- [`cloud/`](cloud/) — Lightweight, self-hostable open-source cloud server (Go 1.24) + embedded mobile-first boiler control PWA + `docker-compose.yml`.
- [`ha-integration/`](ha-integration/) — Local Home Assistant custom integration with mDNS auto-discovery (`climate`, `sensor`, `binary_sensor`, and `number` entities).
- [`docs/`](docs/) — System architecture, OpenTherm/eBus/EMS protocol reference (`PROTOCOLS.md`), and EU CE / RED EN 18031-1 / CRA & boiler safety compliance checklist (`COMPLIANCE.md`).

## Quickstart

### 1. Run the Open-Source Cloud locally
```bash
cd cloud
FERVET_ALLOW_INSECURE_DEV=true go run ./cmd/fervet-cloud
# Open http://localhost:8080
```
Or with Docker:
```bash
cd cloud
docker compose up -d
```

### 2. Run Firmware Unit Tests (no hardware required)
```bash
cd firmware
pio test -e native
```

### 3. Build the Boiler Controller Prototype
See [`hardware/PROTOTYPE_BOM.md`](hardware/PROTOTYPE_BOM.md) and [`docs/PROTOCOLS.md`](docs/PROTOCOLS.md).

## License

- Software (`firmware/`, `cloud/`, `ha-integration/`): **Apache-2.0**
- Hardware (`hardware/`): **CERN-OHL-S v2** (Strongly Reciprocal Open Hardware License)
