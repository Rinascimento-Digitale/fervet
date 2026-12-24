# Boiler Bus Protocols Reference

Fervet supports three major European modulating boiler communication buses over the same galvanically isolated 2-wire hardware front-end (`BUS_A` / `BUS_B`), plus a `demo` simulation profile for bench testing.

## 1. OpenTherm (2-Wire Modulating Bus)

OpenTherm is an open point-to-point protocol used by many European condensing boilers.

### Physical Layer
- **Topology**: 2-wire, polarity-independent (rectified by `MB6S` on Fervet v1).
- **Encoding**: Bi-phase Manchester encoding at **1000 bps** (1 ms per bit, transition in the middle of each bit cell).
- **Master -> Slave (Controller -> Boiler)**: Voltage modulation — Low `<= 7 V`, High `>= 15–18 V` (nominal 24 V bus).
- **Slave -> Master (Boiler -> Controller)**: Current modulation — Low `5–9 mA`, High `17–23 mA`.

### 32-Bit Frame Format

```text
Bit:  31   30..28     27..24    23..16      15..0
     +---+---------+---------+----------+------------+
     | P | MsgType |  Spare  |  DataID  | DataValue  |
     +---+---------+---------+----------+------------+
```

- **Bit 31 (`P`)**: Even parity bit across all 32 bits (total number of `1` bits in the 32-bit word must be even).
- **Bits 30–28 (`MsgType`)**:
  - `0` (`0b000`): Master -> Slave `READ-DATA`
  - `1` (`0b001`): Master -> Slave `WRITE-DATA`
  - `2` (`0b010`): Master -> Slave `INVALID-DATA`
  - `4` (`0b100`): Slave -> Master `READ-ACK`
  - `5` (`0b101`): Slave -> Master `WRITE-ACK`
  - `6` (`0b110`): Slave -> Master `DATA-INVALID`
  - `7` (`0b111`): Slave -> Master `UNKNOWN-DATAID`
- **Bits 27–24 (`Spare`)**: Reserved (`0x0`).
- **Bits 23–16 (`DataID`)**: Parameter identifier. Key IDs used by Fervet:
  - `ID 0` (`Status`): Master flags (CH enable bit 8, DHW enable bit 9) / Slave flags (Fault bit 0, CH mode bit 1, DHW mode bit 2, Flame bit 3).
  - `ID 1` (`TSet`): Control setpoint — central heating flow temperature (`f8.8`, °C).
  - `ID 5` (`ASF-flags / OEM fault code`): Application-specific fault flags and OEM fault code.
  - `ID 17` (`RelModLevel`): Relative modulation level (`f8.8`, `0.0–100.0 %`).
  - `ID 18` (`CHPressure`): Central heating water pressure (`f8.8`, `bar`).
  - `ID 25` (`Tboiler`): Boiler flow water temperature (`f8.8`, °C).
  - `ID 26` (`Tdhw`): Domestic hot water temperature (`f8.8`, °C).
  - `ID 28` (`Tret`): Return water temperature (`f8.8`, °C).
  - `ID 56` (`TdhwSet`): Domestic hot water setpoint (`f8.8`, °C).
- **Bits 15–0 (`DataValue`)**: `u16`, `flag8/u8`, or **`f8.8` signed fixed-point** (`value = int16_t(raw) / 256.0`). For example, `55.5 °C` encodes as `round(55.5 * 256) = 14208 = 0x3780`.

## 2. Vaillant eBus (2400 8N1)

- **Physical Layer**: 2-wire polarity-independent bus, ~24 V idle (recessive), `< 12 V` dominant.
- **Framing**: Standard asynchronous UART at **2400 baud, 8 data bits, No parity, 1 stop bit (`2400 8N1`)**.
- **Arbitration & Telegrams**: Multi-master CSMA/CD bus with `0xAA` sync bytes, 8-bit CRC (polynomial `0x9B`), and `0xA9` byte stuffing (`0xAA -> 0xA9 0x01`, `0xA9 -> 0xA9 0x00`).
- **Key Commands**: `B5 09` (Vaillant boiler registers: flow temp, return temp, water pressure, modulation, fault status) and `B5 10` (controller demand telegram: CH flow target, DHW target, CH/DHW enable flags).

## 3. Bosch / Buderus / Junkers EMS (9600 8N1)

- **Physical Layer**: 2-wire polarity-independent bus, ~15 V idle, `< 5 V` dominant (current-sink TX, voltage-threshold RX).
- **Framing**: Asynchronous UART at **9600 baud, 8 data bits, No parity, 1 stop bit (`9600 8N1`)**, with a UART `BREAK` (> 1 ms low) framing the end of each telegram.
- **Telegram Structure**: `[Src] [Dst] [Type] [Offset] [Data...] [CRC] [BREAK]`, using 8-bit CRC (polynomial `0x0C` / reflected `0x18`).
- **Key Telegrams**: `UBAMonitorFast` (`0x18` — flow temp, modulation %, flame, pressure, service code), `UBASetPoints` (`0x1A` — CH flow target, max burner power), `UBAParameterWW` (`0x33` — DHW setpoint and enable).

## Compatible Boiler Brands & Families

| Brand | Native Bus | Fervet Profile | Notes |
|---|---|---|---|
| **Vaillant** (ecoTEC, ecoCOMPACT) | eBus (2400 8N1) | `ebus` | Direct 2-wire eBus terminals (`+ / -`); OpenTherm via VR33 on select models |
| **Bosch / Buderus / Junkers** (Condens, Logamax, Cerapur) | EMS / EMS+ (9600 8N1) | `ems` | Direct 2-wire EMS (`BB` / orange bus terminals) |
| **Baxi** (Luna, Duo-tec, Prime) | OpenTherm | `opentherm` | 2-wire `OT` / `M1` low-voltage bus terminals |
| **Immergas** (Victrix, Tera, Maior) | OpenTherm / IMG | `opentherm` | OpenTherm-compatible models (verify manual before wiring) |
| **Ariston** (Alteas, Genus, Clas) | OpenTherm (via bridge) / eBusNet | `opentherm` | Models with OpenTherm input or OT-compatible room interface |
| **Ferroli** (Bluehelix, Divacondens) | OpenTherm | `opentherm` | 2-wire `OT` terminals (remove factory bridge when connecting) |

> **Wiring Caution:** Never connect Fervet's `BUS_A / BUS_B` terminals to 230 V AC room-thermostat mains inputs. Always verify in the boiler installation manual that the selected terminal pair is a **SELV low-voltage digital bus** (OpenTherm, eBus, or EMS).
