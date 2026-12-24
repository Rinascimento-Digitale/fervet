# Compliance, Safety & Regulatory Checklist (EU)

## 1. Boiler & Gas Appliance Safety (Non-Negotiable Invariants)

Fervet is strictly a **low-voltage SELV room-controller interface**. It is NOT a gas burner control unit and does NOT participate in the appliance safety chain:

1. **Zero Safety Bypass**: Fervet never bypasses, modifies, or overrides the boiler's internal high-limit over-temperature thermostat (STB), water pressure switch, flue gas temperature/pressure switch, ionization flame supervision, or dual gas solenoid interlocks. All combustion safety functions remain 100% under the certified boiler mainboard.
2. **Galvanic Isolation (> 2.5 kVrms)**: `EL817C` optocouplers (`U3`, `U4`) and a `>= 2.5 mm` PCB creepage/clearance moat isolate the Wi-Fi MCU and USB-C port from the boiler bus terminals.
3. **Fail-Safe Bus Release**: Hardware pulldowns (`100 kOhm`) on `BUS_TX` keep the current-sink modulator off during MCU boot, firmware OTA, crash, or power loss so the boiler bus is never held dominant.
4. **Software Setpoint & Anti-Freeze Clamps**:
   - Central heating flow setpoint clamped to `25.0–75.0 °C` (configurable upper limit <= `75.0 °C`, e.g., `45.0 °C` for underfloor heating).
   - Domestic hot water setpoint clamped to `35.0–60.0 °C`.
   - Anti-freeze protection automatically enforces minimum flow demand when room/water temperature drops below `5.0 °C` while fault-free.
5. **No 230 V AC Mains Contact**: Fervet operates strictly on 5 V USB-C or 5–24 V DC SELV supply and connects only to SELV boiler digital bus terminals (`<= 24–36 V`).

## 2. EU Radio Equipment Directive (RED 2014/53/EU & EN 18031-1)

- **Radio Module**: Uses pre-certified `ESP32-C6-MINI-1-N4` (CE / FCC / IC modular certification for 2.4 GHz Wi-Fi 6).
- **Wi-Fi Only (No BLE)**: Bluetooth is permanently disabled in firmware (`btStop()`) to avoid Bluetooth SIG qualification overhead.
- **EN 18031-1 Cybersecurity (mandatory from August 2025)**:
  - No universal default password: SoftAP onboarding uses per-device credentials stored in NVS.
  - Cloud uplink requires TLS 1.2/1.3 (`wss://` on port 443) and per-device bearer tokens compared in constant time.
  - Local API operates strictly on the user's trusted LAN; unauthenticated cloud mode is disabled by default (`FERVET_ALLOW_INSECURE_DEV` must be explicitly set for local development).

## 3. EU Cyber Resilience Act (CRA) Readiness

- **Secure Boot v2 & Flash Encryption**: Hardware supports ESP32-C6 eFuse Secure Boot v2 + Flash Encryption with a user-programmable `KEY1` BYOK slot so owners retain full right-to-repair and custom firmware flashing.
- **SBOM & Reproducible Builds**: Firmware dependencies are pinned in `firmware/platformio.ini`; cloud server dependencies are pinned in `cloud/go.mod` + `cloud/go.sum` and built into a minimal `FROM scratch` container image.
- **Vulnerability Disclosure**: Security issues can be reported privately to the Rinascimento Digitale maintainers via GitHub Security Advisories.
