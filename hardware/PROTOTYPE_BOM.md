# Fervet v1 — Prototype Bill of Materials (BOM)

Hand-solderable breadboard / perfboard prototype for testing Fervet on an OpenTherm (2-wire), Vaillant eBus, or Bosch/Buderus EMS modulating boiler before ordering the assembled SMT PCB.

## Core Components (Target Prototype Cost: ~16–20 EUR)

| Qty | Component | Purpose | Typical Cost (EUR) |
|---:|---|---|---:|
| 1 | ESP32-C6-DevKitC-1 (or ESP32-C6-MINI-1 breakout) | Wi-Fi 6 MCU (BLE disabled in firmware via `btStop()`) | 6.00 |
| 2 | EL817C (or PC817C) optocouplers, DIP-4 | Galvanic isolation (> 2.5 kVrms) for bus TX and RX paths | 0.50 |
| 1 | MB6S (or DB107) bridge rectifier | Non-polarized 2-wire boiler bus input (`BUS_A` / `BUS_B`) | 0.25 |
| 1 | MMBT2222A / 2N2222A + 2N3906 transistors | Current-sink modulator & bus voltage threshold comparator | 0.30 |
| 1 | SMBJ36CA bi-directional TVS diode (36V) | Surge / ESD protection across boiler bus terminals | 0.25 |
| 1 | 15V Zener diode (BZX84C15) + 1N4148 diode | OpenTherm voltage-level clamp & bus idle bias | 0.15 |
| 1 | Assorted 1/4W resistors (100R, 330R, 1k, 4.7k, 10k, 47k) | Optocoupler LED drive, current-sense, and pull-ups | 0.40 |
| 1 | 4-pin removable screw terminal (KF2EDG-3.5mm) | `BUS_A`, `BUS_B` (boiler) + `THERM_A`, `THERM_B` (passthrough) | 0.60 |
| 1 | 5V USB-C power adapter (or 5–24V DC buck module) | Isolated digital supply (never draws operating power from boiler bus) | 3.00 |
| 1 | 3D-printed enclosure (`enclosure/fervet_proto_case.stl`) | Compact `50 × 34 × 14 mm` case with wall-mount clearance | 0.90 |

## Optional Bench Test Rig

- 24V DC bench power supply with current limit set to 30 mA + 1 kOhm series resistor to simulate an OpenTherm / eBus boiler bus without connecting to a live gas appliance.
- Logic analyzer or USB-UART adapter to inspect 32-bit OpenTherm Manchester frames (1000 bps), eBus (2400 8N1), or EMS (9600 8N1) traffic on `BUS_TX` / `BUS_RX`.
