# Fervet v1 — Universal Isolated Modulating Boiler PCB Specification

## Design Goals

1. **Single compact PCB (`46.0 × 30.0 mm`)** sized to mount cleanly beside a condensing boiler, inside a boiler wiring box, or on a wall next to an existing room thermostat.
2. **Complete galvanic isolation (> 2.5 kVrms)** between the ESP32-C6 digital domain and the boiler 2-wire control bus:
   - Polarity-independent front-end via bridge rectifier (`MB6S`) + bi-directional surge protection (`SMBJ36CA` TVS).
   - Dual `EL817C` optocouplers (`U3` TX, `U4` RX) isolating the MCU from bus ground loops and boiler mains-referenced control boards.
   - Current-sink / voltage-modulation stage (`MMBT2222A` + shunt resistor + Zener clamp) supporting **OpenTherm** (voltage modulation master 7V/17V, current modulation slave 5–9 mA / 17–23 mA), **Vaillant eBus** (2400 8N1, ~24V idle / < 12V dominant), and **Bosch/Buderus EMS** (9600 8N1, ~15V idle / < 5V dominant).
3. **Thermostat Passthrough (`THERM_A` / `THERM_B`)**: 4-pin removable 3.5 mm terminal block (`BUS_A`, `BUS_B`, `THERM_A`, `THERM_B`) allowing an existing room thermostat or diagnostic monitor to be wired cleanly in parallel or isolated via jumper pads (`JP1`, `JP2`).
4. **Wi-Fi Only (No BLE)**: Uses `ESP32-C6-MINI-1-N4` with Bluetooth radio permanently disabled in firmware (`btStop()`) to avoid Bluetooth SIG qualification overhead.
5. **Dual-Input Power**:
   - Primary: USB-C 5V (with `CC1/CC2` 5.1 kOhm pulldowns).
   - Auxiliary: 5–24V DC input via `TPS560430YFDBVR` synchronous buck regulator (3.3V, 600 mA max) with Schottky OR-ing diodes (`SS34`), `SMBJ24A` TVS, and 500 mA resettable polyfuse (`MF-MSMF050`).
6. **EU RED / CRA Ready**: Hardware supports Secure Boot v2 + Flash Encryption with user-programmable `KEY1` BYOK slot.

## GPIO Allocation (`ESP32-C6-MINI-1-N4`)

| GPIO | Signal | Direction | Description |
|---|---|---|---|
| GPIO4 | `BUS_TX` | Output | Drives `EL817C` (`U3`) optocoupler -> current-sink / voltage modulator on boiler bus |
| GPIO5 | `BUS_RX` | Input (pull-up) | Active-low isolated bus receive from `EL817C` (`U4`) optocoupler |
| GPIO6 | `BUS_MODE_SEL` | Output | Selects bus impedance / modulation threshold (LOW = OpenTherm master, HIGH = eBus/EMS UART) |
| GPIO7 | `STATUS_LED` | Output | Status indicator LED (active-high: solid = connected, blink = flame active) |
| GPIO9 | `BOOT_BTN` | Input (pull-up) | Factory reset / SoftAP onboarding trigger (hold 5 s) |
| GPIO12 / GPIO13 | `USB_D- / USB_D+` | I/O | Native USB-Serial/JTAG flashing & debug console |

## Mechanical & Clearance Rules

- **Board size**: `46.0 × 30.0 mm`, 2-layer FR-4, 1.6 mm thickness, 1 oz copper.
- **Isolation moat**: Minimum `2.5 mm` creepage/clearance barrier between the ESP32-C6 digital ground plane and the boiler bus domain (`BUS_A`, `BUS_B`, `THERM_A`, `THERM_B`). No copper pour, traces, or mounting holes bridge the moat.
- **Antenna keep-out**: `ESP32-C6-MINI-1` PCB antenna placed on the `-X` edge opposite the terminal block with full copper keep-out on both layers.
- **Connectors**:
  - `-X` edge: USB-C receptacle (centered)
  - `+X` edge: 4-pin 3.5 mm removable screw terminal (`BUS_A`, `BUS_B`, `THERM_A`, `THERM_B`) + optional 2-pin 5–24V DC header.
