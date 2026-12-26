# BMU4 Open-SBox Firmware (`BMU_Logic_V1`)

Open-source **STM32F103RBT6** firmware for Damien Maguire's `BMU_Logic_V1` replacement logic board on the BMW BMU4 / SME bottom sensor board.

This is the `firmware/` folder of [`damienmaguire/bmu4-sme`](https://github.com/damienmaguire/bmu4-sme).

It replaces the VIN/crash-locked OEM TC275 brain and turns the BMU4 sensor board + contactors into a **drop-in ZombieVerter BMW PHEV SBox** (`ShuntType = 2`).

---

## Architecture

Built on `libopeninv` + `libopencm3` (same parameter console, flash storage, and CAN conventions as ZombieVerter and 8HP-TCU):

- `include/board_pins.h` — Single-file hardware pin map (verified KiCad pins + clearly marked `TODO(Bob)` stub pins).
- `src/tpl_mc33664.cpp` — MC33664ATL1EG TPL bridge driver: polled SPI1 Master TX (1.125 MHz, Mode 1), SPI2 Slave RX with `DMA1 Ch4` and clean per-transaction re-arm, DWT microsecond wake-up pulses, 40-bit BCC framing, and 256-byte CRC-8 (`0x2F`, init `0x42`) lookup table.
- `src/bmu4_afe.cpp` — Dual MC33772BTC0AE (CID 1 & CID 2) state machine: Wake -> CID1/CID2 + `BUS_SW` + OEM BMU4 config (`SYS_CFG1 = 0x0A01`, `SYS_CFG2 = 0x0300`, `ADC_CFG = 0x04BF`, `ADC2_OFFSET_COMP = 0x4000`, per-node `GPIO_CFG1` `0x1551`/`0x0055`, fault clear) -> 10 ms poll loop with periodic `ADC_CFG` (`0x?C3F`) SOC refresh and all 6 BMU4 read blocks (`0x03`×4, `0x1D`×1, `0x24`×3, `0x2D`×5, `0x3B`×6, `0x41`×10).
- `src/sbox_can.cpp` — Byte-for-byte ZombieVerter BMW PHEV SBox CAN protocol.
- `src/contactor_ctrl.cpp` — Direct contactor control from ZombieVerter `0x100`/`0x300` with make-before-break precharge overlap and local CAN timeout, HVIL, and TPL failsafes.

---

## Verified ZombieVerter PHEV SBox CAN Protocol (500 kbps)

Verified directly against ZombieVerter `src/bmw_sbox.cpp` and `src/utils.cpp` (`ShuntType == 2`):

### RX from ZombieVerter (sent every 10 ms)

| CAN ID | DLC | Bytes | Meaning |
|---|---|---|---|
| `0x300` | 4 | `[0xFF, 0xFE, 0xFF, 0xFF]` | Byte 1 == `0xFE` enables contactor closing. |
| `0x100` | 4 | `[CCByte, (ctr<<4)\|0x1, 0xFF, CRC8]` | Direct contactor command. `CCByte`: `0x00` = All OFF, `0xA6` = Main Neg + Precharge ON, `0xAA` = Main Neg + Main Pos ON. `CRC8` = Maxim/Dallas CRC-8 (poly `0x31` reflected, init `0x00`) over 8 bytes `[b0, b1, b2, 0, 0, 0, 0, 0]`. **CCS note**: unmodified ZombieVerter `bmw_sbox.cpp` does not send separate CCS bits (`byte[2]=0xFF`); when CCS CAN support is enabled (`CcsMode=1`), `CCByte=0xEA` or `byte[2]=0xAA` (with `CCByte=0xAA`) closes `CCS_POS`/`CCS_NEG` only after precharge completes. |

### TX to ZombieVerter (default every 10 ms)

| CAN ID | DLC | Encoding | Meaning |
|---|---|---|---|
| `0x200` | 4 | Signed 24-bit LE in bytes `[0..2]` | Shunt current in **mA** (ZombieVerter divides by 1000 -> `idc` in A). |
| `0x210` | 4 | Signed 24-bit LE in bytes `[0..2]` | Battery / Pack voltage in **mV** (ZombieVerter divides by 1000 -> `udc2` in V; values `>= 600000` mV ignored). |
| `0x220` | 4 | Signed 24-bit LE in bytes `[0..2]` | Output / Link voltage in **mV** (ZombieVerter divides by 1000 -> `udc` in V; values `>= 600000` mV ignored). |

---

## Pin Map (`STM32F103RBT6`, LQFP-64)

### Verified from `BMU_Logic_V1` KiCad Schematic

| Function | Pin(s) | Notes |
|---|---|---|
| MC33664 TX (`SPI1`) | `PA4` CSB_TX, `PA5` SCLK_TX, `PA7` DATA_TX | Master, 8-bit, CPOL=0 CPHA=1, 1.125 MHz, polled TX |
| MC33664 RX (`SPI2`) | `PB12` CSB_RX, `PB13` SCLK_RX, `PB15` DATA_RX | Slave, hardware NSS, 8-bit, CPOL=0 CPHA=1, `DMA1 Ch4` |
| MC33664 Control | `PB0` TPL_EN, `PB1` TPL_INTB | Active-high enable; input pull-up on INTB |
| CAN1 (`SN65HVD230`) | `PA11` CAN_RX, `PA12` CAN_TX | 500 kbps bxCAN |
| Console / WiFi (`J2`) | `PB10` USART3_TX, `PB11` USART3_RX | 115200 baud, `DMA1 Ch2/Ch3` (libopeninv terminal) |
| Activity LED (`D3`) | `PC13` | Active-low (2.5 Hz = TPL OK, 1 Hz = waiting for TPL) |

### Stubbed Pins (Pending Bob's Final `BMU_Logic_V1` Schematic)

All stubbed in `include/board_pins.h` on unused `PC0..PC1` and `PC6..PC11`:

- `CONT_MAIN_POS` (`PC6`), `CONT_MAIN_NEG` (`PC7`), `CONT_PRECHARGE` (`PC8`), `CONT_REED_LS` (`PC9`) -> 2× `NCV8402ADDR2G` inputs.
- `CONT_CCS_POS` (`PC0`), `CONT_CCS_NEG` (`PC1`) -> 3rd `NCV8402ADDR2G` inputs (CCS fast-charge contactors, interlocked so they only close when main contactors are closed, precharge is off, and all CAN/HVIL/TPL failsafes are clear).
- `HVIL_IN` (`PC10`), `KL15_IN` (`PC11`) -> interlock and ignition inputs.

---

## Live Calibration Parameters (USART3 / WiFi Console)

Connect at 115200 baud on `USART3` (`J2`) or over the ESP8266 web interface:

- **Shunt**: `ShuntR_uOhm` (default `49` uOhm from 10 A pulse analysis), `CurrSign` (`1`/`-1`), `CurrOffset_mA`, `CurrSource` (`0=CID1`, `1=CID2`, `2=Avg`).
- **Voltages**: Watch live raw AFE pin voltages `cid1_an0..6` and `cid2_an0..6` (in mV) on the bench while applying HV, then set `PackV_Chan` / `PackV_Scale` / `PackV_Offset`, `LinkV_Chan` / `LinkV_Scale` / `LinkV_Offset`, and `DcInV_Chan` / `DcInV_Scale`.
- **Bench Bring-Up**: Before HVIL or contactors are wired, set `HvilEnable 0` (and `TplFailsafe 0` for CAN-only contactor tests) via `set` and `save`.

---

## Building

Requires `arm-none-eabi-gcc` and `make`.

`libopeninv` and `libopencm3` are git submodules (unmodified, same commits as the 8HP-TCU build: `libopeninv` `18feecd`, `libopencm3` `3413ef8`). After cloning the repo, fetch them:

```bash
git submodule update --init --recursive
```

`make` also fetches and builds `libopencm3` for STM32F1 automatically if it is missing.

Build the ELF, BIN, and HEX images:

```bash
make
```

Build and populate `firmware-out/` with `.bin`, `.hex`, and `SHA256SUMS.txt`:

```bash
make release
```

Clean build artifacts:

```bash
make clean
```
