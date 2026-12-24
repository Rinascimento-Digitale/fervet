# Fervet v1 — Schematic Architecture Notes

## 1. Power Domain (Digital Side)

```text
USB-C VBUS (5V) ──[SS34]──┐
                          ├──► [TPS560430YFDBVR Buck] ──► 3V3_DIG (600 mA max)
AUX_VIN (5-24V) ──[SS34]──┘    (4.7 uH inductor, 22 uF X5R output cap)
  + SMBJ24A TVS + 500mA PPTC
```

- Reverse-polarity and surge protection via `SS34` Schottky OR-ing diodes, `SMBJ24A` TVS, and 500 mA resettable polyfuse (`MF-MSMF050`).
- `CC1` and `CC2` on USB-C each pulled to `GND` via `5.1 kOhm` 1% resistors for reliable 5V negotiation with USB-C PD chargers.
- The digital power rail is strictly isolated from the boiler bus — Fervet never draws MCU operating current from `BUS_A` / `BUS_B`.

## 2. Isolated Boiler Bus Front-End (`BUS_A / BUS_B`)

```text
BUS_A ──┬──[SMBJ36CA]──┬──► [MB6S Bridge Rectifier] ──► BUS_POS / BUS_NEG
BUS_B ──┴──────────────┘                                     │
                                                             ├── TX Current-Sink Stage:
THERM_A ──[JP1]── BUS_A                                      │   U3 (EL817C) -> Q1 (MMBT2222A)
THERM_B ──[JP2]── BUS_B                                      │   + 100R emitter shunt + 15V Zener
                                                             │
                                                             └── RX Threshold Stage:
                                                                 10k / Zener divider -> Q2 (MMBT3906)
                                                                 -> U4 (EL817C) LED -> GPIO5 (BUS_RX)
```

- **Polarity independence**: The `MB6S` bridge rectifier ensures `BUS_A` and `BUS_B` can be wired in either polarity without damaging the board or inverting the protocol.
- **Transient protection**: `SMBJ36CA` bi-directional 36V TVS clamps lightning/switching transients on long boiler-to-room cable runs while remaining completely transparent up to normal OpenTherm (24V), eBus (24V), and EMS (15V) voltages.
- **TX path (`U3` `EL817C` + `Q1` `MMBT2222A`)**:
  - `GPIO4` (`BUS_TX`) drives `U3` LED through `330 Ohm` (`R4`), with a `100 kOhm` pulldown (`R9`) ensuring the bus modulator stays **idle/high-impedance** during MCU boot, reset, or power loss.
  - When `U3` conducts, `Q1` pulls the rectified bus down through the current-limiting shunt, creating a crisp dominant level for OpenTherm Manchester pulses, eBus 2400 baud UART bits, or EMS 9600 baud UART bits.
- **RX path (`Q2` + `U4` `EL817C`)**:
  - Senses bus current/voltage transitions on the isolated side and drives `U4` LED.
  - `U4` phototransistor pulls `GPIO5` (`BUS_RX`, 10 kOhm pull-up to `3V3_DIG`) low on received pulses.
- **Thermostat passthrough (`THERM_A / THERM_B`)**:
  - Solder jumpers `JP1` and `JP2` (closed by default) connect `THERM_A/B` directly to `BUS_A/B` so an existing room thermostat or commissioning meter can remain connected in parallel. Cutting `JP1/JP2` isolates the passthrough terminals if only the boiler bus is used.
