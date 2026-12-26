# BMU4 / SME Sense-Link Notes (open-SBox)

Owner goal: replace the VIN/crash-locked TC275 with an STM32 that talks to the existing bottom sensor board over TPL (MC33664 + two MC33772BTC0AE). Contactors/precharge/HVIL stay in scope as GPIO/driver map. Vehicle CAN map, CSC, and immobiliser are **out of scope** (ignore / do not port).

Label legend: **[CONFIRMED]** firmware or Saleae evidence · **[ANALYSIS]** reasoned from public NXP map + evidence · **[HYPOTHESIS]** plausible but unproven · **[FALLBACK]** use if firmware path stays dark.

Hardware ground truth is as provided by Damien (Panasonic SME BMU4 H, both pyros fired, etc.).

---

## A. Identity / load map / tool notes

| Item | Value | Tag |
|---|---|---|
| SWE | `swfl_0000c16c` | [CONFIRMED] XML |
| Preferred version | `BMS-Z KDx 009.000.010.a` | [CONFIRMED] |
| Also on disk | `007.000.000`, older `b8f2` / `001.000.000` | [CONFIRMED] |
| Participant | `X_BMS-Z` | [CONFIRMED] |
| Platform stamp | `MG1CA770_Z2ZA` / Bosch MDG1 family | [CONFIRMED] |
| Bootloader ref | `btld-0000b8de` | [CONFIRMED] |
| Compression | NRV (nrv2b_8) | [CONFIRMED] |
| Load base | `0x80190100` … `0x805FFD9F` | [CONFIRMED] |
| Signature seg | `0x805FFDE0`, ECDSA-384 / SHA-512 | [CONFIRMED] presence/alg only — **no key material extracted** |
| Decompressed 009 | `/workspace/sp51/bmu4/analysis/swfl_0000c16c_80190100_009.bin` (4 652 192 bytes) | [CONFIRMED] |
| Decompressed 007 | `..._007.bin` (same uncompressed size) | [CONFIRMED] |
| MCU class | TriCore / AURIX TC27x-class (matches SAK-TC275TP) | [CONFIRMED] by load map + Ghidra `tricore:LE:32:tc29x` analysis |
| Tooling used | `bmw_nrv_decomp`, Ghidra 12.2 headless, radare2 tricore, Saleae Decode11/12 from public repo | |

ASW has **very few** sensor-related ASCII strings (Bosch MG1 platform baggage dominates). Prefer binary/Saleae evidence over string hunts.

Public cross-check: [damienmaguire/bmu4-sme](https://github.com/damienmaguire/bmu4-sme) README + `logs/Decode*`.

---

## B. TPL / MC33664 / MC33772 driver path in ASW

### What is on the wire (Saleae) — framing

SPI on MC33664 pads: **CPOL=0, CPHA=1, 16-bit** [CONFIRMED] user/Saleae.

This is **not** a raw 40-bit BCC dump on the CS. OEM packs a short header the PHY/slave stack understands:

**READ** [CONFIRMED Saleae Decode11/12]:

```
MOSI word0 = N           ; number of 16-bit register values to return
MOSI word1 = (reg << 8) | tag
```

Then N response beats. In the full TX+RX capture each beat is a **data** word (bit15 usually clear for cfg; set for meas) paired with a **status** word that has **bit15 set** and encodes `(0x8000 | (reg<<8) | tag_echo)`.

**WRITE** [CONFIRMED Saleae rare frames]:

```
MOSI word0 = data_value
MOSI word1 = (reg << 8) | tag
```

**Tag** [CONFIRMED]: low nibble cycles `1,5,9,D` (and with high nibble `1` or `2`):  
`0x11,0x15,0x19,0x1D,0x21,0x25,0x29,0x2D`.  
**High nibble 1 vs 2 = the two MC33772 nodes (CID-correlated)** [CONFIRMED Dig2] — not a live/stale half. See §D/§H. `thi=1` carries Damien’s scaled `000A/41` pack map; `thi=2` is the other pyro-well (3B often `0x8000`).

### Polled register blocks ↔ NXP map

The README “blocks” are **MC33772B register start addresses**, not opaque OEM IDs [CONFIRMED cross-ref to public `bcc_mc3377x.h`]:

| Saleae count | Start | NXP register | Covers (count) | Role |
|---|---|---|---|---|
| `0004` | `0x03` | `SYS_CFG1` | SYS_CFG1…ADC_CFG | heartbeat / config shadow |
| `0001` | `0x1D` | `GPIO_CFG1` | one reg | GPIO / precision I/O config |
| `0003` | `0x24` | `FAULT1_STATUS` | FAULT1..3 | fault status |
| `0005` | `0x2D` | `CC_NB_SAMPLES` | … through `MEAS_ISENSE2` | coulomb + isense |
| `0006` | `0x3B` | `MEAS_CELLX` (33772 start) | 6 regs → `0x40` | analog cluster A (often `0x8000` on 0-cell) |
| `000A` | `0x41` | `MEAS_ANX` start | 10 regs → `0x4A` | AN + IC_TEMP + VBG (pack/link/DC-CP/temps) |

`I_MEAS_EN` = **SYS_CFG1 bit 9** (`0x0200`) [CONFIRMED] NXP public header.  
`MEAS_ISENSE1/2` = `0x30`/`0x31`; coulomb = `0x2D`–`0x2F` [CONFIRMED].

### ASW driver path

- Static packed poll table of `(count,reg)` **not found** as a simple byte array [ANALYSIS] — schedule is likely code-built or descriptor-based with stride we have not locked.
- Ghidra finds heavy use of AUTOSAR-style `Det_ReportError`-like helper @ `0x801F7820` (args look like module/api/error — **do not confuse** immediates `0x41`/`0x3B` near those calls with BCC register IDs) [CONFIRMED].
- QSPI3/QSPI4 config table @ VA `0x801AA820` [CONFIRMED]: `{F0002600, buf 700034BC, …}` + sibling `F0002700` — MC33664 TX/RX; init `FUN_8021841C` → `FUN_80218CDE`. Frame packer `(count,(reg<<8)|tag)` still not named; replay Saleae 16-bit words [ANALYSIS].
- GPIO port base pointer table @ `0x801A136C` lists P00/P01/P02/P10/P11/P13/P14/P15/P20/P22/P23/P33/P40… [CONFIRMED] — see §F for Dig3 Dio/TLE status (net names still dark).

---

## C. Exact request frames (hex)

Steady-state READ templates [CONFIRMED Saleae Decode11] — substitute any cycling tag:

```
0004  03tt    ; SYS_CFG1..ADC_CFG (N=4)   tt ∈ {11,15,19,1D,21,25,29,2D}
0001  1Dtt    ; GPIO_CFG1 (N=1)
0003  24tt    ; FAULT1..3 (N=3)
0005  2Dtt    ; coulomb + isense (N=5)
0006  3Btt    ; MEAS_CELL cluster (N=6)
000A  41tt    ; MEAS_AN cluster (N=10)   ← pack/link/DC-CP/temps live here
```

Concrete examples seen repeatedly:

```
0004 031D
0001 1D11
0003 2415
0005 2D19
0006 3B1D
000A 4111
```

Periodic **ADC_CFG write** (~every 10 ms, often prefixed before a SYS_CFG1 read) [CONFIRMED]:

```
xC3F  06tt    ; data high-nibble cycles 0..F ; reg=0x06 ADC_CFG
```

e.g. `0C3F 060B`, `1C3F 060F`, `2C3F 0603`, `3C3F 0607`, …

Burst / init config example [CONFIRMED Saleae] — **`0x0A01` already has `I_MEAS_EN` (bit9) set**:

```
0A01 0303   ; SYS_CFG1 = 0x0A01 (bits 0,9,11 — I_MEAS_EN=1)
0300 0407   ; SYS_CFG2-ish
04BF 060B   ; ADC_CFG
0000 080F
4000 0712
```

Fault clear [CONFIRMED]:

```
0000 24tt / 25tt / 26tt
```

If firmware tables stay elusive, **[FALLBACK]**: replay the Decode11 schedule above verbatim from STM32; it is sufficient for V/temp bring-up.

---

## D. SYS_CFG1 / I_MEAS_EN write path · MEAS_ISENSE / COULOMB read path

### Dig1 verdict — `DAT_7000a2ac` bit9 ↛ SYS_CFG1 [CONFIRMED]

`FUN_80203F86` sets bit9 of DSPR `DAT_7000a2ac` after `FUN_80203EE6` → `FUN_8020CB0A` → `FUN_8020C46C`. That latch is **only** touched by four local funcs (`80203ca6/03d12/03f86/04164`). **No TPL/SPI consumer** of this bit was found. `FUN_8020C46C` is a generic multi-caller wait (HSM/SHE-style codes), not BCC. Coincidence of bit position `0x200` with `I_MEAS_EN` is **not** a wire path. **REFUTED** as the SYS_CFG1 feed.

No pyro/HVIL/PSS precondition was found on that SW latch [ANALYSIS] — and it would not matter for TPL anyway.

### On the wire (this donor) — corrected

| Observation | Tag |
|---|---|
| Steady `SYS_CFG1 = 0x0A01` = bits `{0, 9, 11}` → **`I_MEAS_EN` (bit9) IS SET** | [CONFIRMED] Decode11/12 — prior “bit9=0” claim was a mis-parse of `0x0A01` |
| Mid-init writes `0x0801`, `0x0841` (bit9 clear / +GO2DIAG) then final `0x0A01` for **both** tag_hi 1 and 2 | [CONFIRMED] |
| `MEAS_ISENSE1` (`0005/2D` word3) still often `0x8000`/`0xFFFF` despite enable; `MEAS_ISENSE2` (word4) ~`0x8305` looks live | [CONFIRMED] Decode12 |
| Pack/link/DC-CP/temps in `000A/41` live with HV up | [CONFIRMED] user + Saleae |

So OEM **does** enable the current chain on this fired-PSS unit. Stuck/odd isense is **not** explained by a cleared SYS_CFG1 bit9 — look at PSS continuity into the AFE, faults (`0003/24`), and which node owns the shunt [ANALYSIS].

### OEM enable / init write sequence (STM32 recipe) [CONFIRMED Saleae Decode11 ~t=4.878]

```
0001 0115          ; READ  INIT
0011 011A          ; WRITE INIT data=0x0011 (CID=1 | BUS_SW)
0001 012D          ; READ  INIT (tag_hi=2)
…                  ; batch may already include 0A01 03xx
1551 1D16          ; GPIO_CFG1  thi=1 node
0055 1D2A          ; GPIO_CFG1  thi=2 node
0C3F 060F          ; ADC_CFG
0801 0312 / 0841 0316 / 0600 051A   ; SYS_CFG1 mid + SYS_CFG2, thi=1
0801 032E / 0841 0322 / 0600 0526   ; same, thi=2
0000 0512 / 0A01 0316               ; final SYS_CFG1=0x0A01 (I_MEAS_EN), thi=1
0000 052A / 0A01 032E               ; final SYS_CFG1=0x0A01, thi=2
```

Then enter the steady poll (§C) with ADC_CFG heartbeat. **Do not write `0x0C01`** thinking you need to “add” bit9 — `0x0A01` already has it; use RMW only if you must preserve other live bits.

### Dig2 — tag high-nibble = CID / node [CONFIRMED]

| Evidence | thi=1 (`1x`) | thi=2 (`2x`) |
|---|---|---|
| GPIO_CFG1 | `0x1551` | `0x0055` |
| `0006/3B` | all six words live ~`0xB2xx` | w1–w3 often `0x8000` |
| `000A/41` | Damien’s pack/link/DC-CP scales (w6 ~`0x83B0`) | different divider assignment |
| INIT | WRITE `0011 011A` assigns CID=1 + bus switch | subsequent polls use `2x` tags |

**Damien:** use **tag_hi=1** for the `000A/41` (and live `3B`) cluster you already scaled; use **tag_hi=2** for the other pyro-well / 0-cell-like node. [HYPOTHESIS] thi=1↔CID1, thi=2↔CID2 after BUS_SW.

### Read path for STM32

1. Poll `0005 2Dtt` → `CC_NB_SAMPLES`, `COULOMB_CNT1`, `COULOMB_CNT2`, `MEAS_ISENSE1`, `MEAS_ISENSE2` (both tag halves).
2. Poll `000A 41tt` with **tt high-nibble 1** for pack/link/inlet/temps (user scale factors).
3. Enable = replay init above (ends at `0A01 03tt`); close PSS loops on the bench, then watch `2D` word3/4 under known current.


## E. Does stock code ever enable current when pyro monitors read open?

| Evidence | Tag |
|---|---|
| Fired-PSS Decode11/12: steady SYS_CFG1=`0x0A01` has **I_MEAS_EN=1** | [CONFIRMED] corrected Dig1 |
| Config writes still occur (ADC_CFG heartbeat, GPIO_CFG1 per node, final `0A01`) — TC275 is talking | [CONFIRMED] |
| `MEAS_ISENSE1` often remains `0x8000` anyway → gate is **not** “bit9 never written” | [CONFIRMED] |
| Whether open PSS continuity, fault bits, or shunt-node choice keeps ISENSE1 invalid is **not fully proven** | [HYPOTHESIS] open |
| `DAT_7000a2ac` bit9 is unrelated SW status — not a pyro gate for TPL | [CONFIRMED] Dig1 |

**Bottom line for open-SBox:** replay OEM init (`0A01` + per-node GPIO_CFG1), close PSS loops with resistors, then validate `0005/2D`. Do not wait for a special “set bit9” that OEM already performed on this unit.


## F. Contactor / precharge / HVIL / reed

| Finding | Tag |
|---|---|
| Contactors are a **separate loom into the logic board**, not driven by the bottom PCB | [CONFIRMED] hardware |
| Bottom board = isolated HV sensing only; reed coil 5 V from logic, **low-side drive across mezzanine** | [CONFIRMED] hardware |
| ASW GPIO port base table @ `0x801A136C` → P00,P01,P02,P10,P11,P13,P14,P15,P20,P22,P23,P33,P40 (+`F0036000`) | [CONFIRMED] Dig3 |
| Dio helpers: `FUN_8023F9CA` (out, type==2), `FUN_8023F80E` (in mirror, type==3); map via `FUN_802547D2` + ROM `@801A58C2` | [CONFIRMED] |
| TLE9263BQX SBC on board — contactor HS likely behind SBC SPI +/or discrete NCV/HS; **coil↔register map NOT decoded** | [CONFIRMED] hw / [ANALYSIS] gap |
| QSPI3/4 @ `0x801AA820` is MC33664 path, not contactor | [CONFIRMED] |
| Named contactor/precharge/HVIL/reed **pin ↔ net map: still dark** | [ANALYSIS] gap |
| Pyro monitors primarily on **bottom AFEs** (PSS1/PSS4); not required on TC275 for STM32 sense replay | [CONFIRMED] hardware |

### Pin-candidate cheat-sheet (partial) [HYPOTHESIS]

| Candidate | Dir | Who | Evidence |
|---|---|---|---|
| Dio channels with desc type 2 | OUT | `FUN_8023F9CA` / `FUN_8023FC6A` | contactor ± / precharge / reed LS candidates |
| Dio channels with desc type 3 | IN | `FUN_8023F80E` | HVIL / sense inputs |
| ROM pairs `@801A58C2` (mod,ch) | — | `FUN_802547D2` | first 16: (0,9)(0,2)(0,1)(2,4)(4,4)(0,4)(0,0)(3,4)(2,6)(1,3)(1,5)(1,4)(0,5)(1,0)(1,1)(4,0) |
| AFE `GPIO_CFG1` `0x1551` / `0x0055` | AFE I/O | TPL WRITE | pyro/NTC routing on sense board — **not** contactor coils |

**[FALLBACK] for STM32:** drive contactors with dual NCV8402D / TLE9104SH as planned; reed low-side on the mezzanine pin Damien already identified; treat HVIL as a digital input once buzzed out. Firmware net names are a follow-up, not a TPL blocker.


## G. VIN / crash / pyro lock flags — ignore / do not port

| Topic | Action |
|---|---|
| VIN bytes | **Do not extract / do not port** — brain is being discarded |
| Crash / PSS latches in TC275 | Ignore for SBox; PSS **electrical** loops still matter on the sensor board |
| Immo / ISN / HSM secrets / ECDSA private material | Presence of signed SWE only; **no secrets reported** |
| Vehicle CAN / CSC | **Out of scope** — one-line: ignore |

Signature metadata (alg/length/address) is in XML only for identity — not needed on STM32.

---

## H. STM32 replay cheat-sheet

Suggested bring-up order:

1. **Power / PHY**  
   - MC33664: VDD=5 V, VIO=3.3 V OK on replacement [CONFIRMED] user.  
   - EN high, INTB pulled up (4.7 k), watch INTB if using interrupt mode (OEM poll works without probing INTB).

2. **SPI**  
   - Master TX SPI: mode 1 (CPOL=0,CPHA=1), 16-bit.  
   - Separate RX SPI slave as in Damien’s pin plan (DATA_RX on MOSI of slave SPI).

3. **First traffic = pure poll replay** [FALLBACK = best path now]  
   - Rotate tag `tt` through `{0x11,0x15,0x19,0x1D,0x21,0x25,0x29,0x2D}` (both CID halves).  
   - Every ~10 ms: `xC3F 06tt` (ADC_CFG) then the six READ templates in §C.  
   - Parse **`000A/41` with tag_hi=1** using Damien’s scale factors for pack/link/DC-CP/NTC; treat tag_hi=2 as the other node.

4. **Init + current channel** (PSS loops closed on bench)  
   - Replay §D OEM init (INIT CID, per-node GPIO_CFG1 `1551`/`0055`, final **`0A01 03tt`** — already has `I_MEAS_EN`).  
   - Confirm `0005/2D` word3/4 behaviour under known current; check `0003/24` faults if still `0x8000`.  
   - Do **not** expect a separate “set bit9” beyond `0x0A01`.

5. **CRC / BCC**  
   - OEM 16-bit framing hides classic 40-bit BCC CRC on the Saleae view [CONFIRMED].  
   - If a naked MC33772+transformer test is needed later, use NXP BCC CRC from the public driver; for **drop-in MC33664 replay of OEM frames, CRC is already inside whatever the PHY expands** — replay the 16-bit words as captured [ANALYSIS].

6. **Init extras**  
   - GPIO_CFG1 writes `1551` (thi=1) / `0055` (thi=2) — required per node [CONFIRMED].  
   - Fault clears to `24/25/26`.  
   - Include with §D init if slaves NAK or stick in fault.

7. **Contactor path**  
   - Independent of TPL; implement ZombieVerter `0x100`/`0x300` style commands in STM32 CAN as planned — no need to port TC275 CAN stacks.

---

## Supporting extracts

Under `/workspace/sp51/bmu4/analysis/`:

| File | Contents |
|---|---|
| `swfl_0000c16c_80190100_009.bin` | Decompressed preferred ASW @ `0x80190100` |
| `swfl_0000c16c_80190100_007.bin` | Decompressed 007 |
| `extraction_manifest.json` | Identity / load map |
| `tpl_poll_frames.md` | Frame catalog |
| `sys_cfg1_saleae.txt` | Observed SYS_CFG1 / isense notes |
| `bcc_mc3377x.h` | Public NXP register map (reference) |
| `extract_imeas_scalars.txt` | Ghidra scalar hits (0x200, regs, …) |
| `extract_enable_chain_decomp.txt` | Decomp of bit9 enable chain |
| `extract_port_table.txt` | GPIO port base table |
| `extract_identity_strings.txt` | Identity strings only |
| `saleae/` | Decode2/3/4/11 + Decode12 head |
| `dig1_imeas_chain.txt` / `dig1_imeas_verdict.txt` | Dig1 Ghidra chain + verdict |
| `dig2_tag_cid_saleae.txt` | Dig2 tag_hi ↔ CID Saleae proof |
| `dig3_gpio_map.txt` / `dig3_gpio_contactor_map.txt` | Dig3 Dio/port/TLE notes |
| `dig4_dio_qspi.txt` / `dig5_qspi_init.txt` | Dio drivers + QSPI3/4 init |
| `ghidra_proj/` | TriCore database for further digs |

---

## Open questions / next firmware digs

1. ~~`DAT_7000a2ac` bit9 → SYS_CFG1~~ **REFUTED** (Dig1); wire already uses `0x0A01` with I_MEAS_EN.
2. ~~tag high-nibble 1 vs 2~~ **CONFIRMED CID/node select** (Dig2); fine-tune CID number ↔ thi if needed.
3. Lock the **function** that builds `(count,(reg<<8)|tag)` on top of QSPI3/4 init @ `0x801AA820` / `FUN_8021841C` (path identified; packer still unnamed).
4. Resolve **Dio channel index → PCB net** for contactor ± / precharge / HVIL / reed (type 2/3 tables + live toggle or schematic).
5. Map **TLE9263** HS outputs / SBC SPI to contactor coils.
6. Why `MEAS_ISENSE1` stays `0x8000` with I_MEAS_EN=1 — PSS loop vs fault vs wrong node shunt [HYPOTHESIS].
7. Optional: 009 vs 007 delta around sense-link.


---

## Dig6: shunt pulses (Decode6 / Decode12), see `analysis/dig6_shunt_pulses.md`

- **Open question 6 is resolved [CONFIRMED, capture].** ISENSE works on both AFEs (CID1 and CID2).
  - `MEAS_ISENSE1` reads 0x8000/0xFFFF with no current and 0xFFCC/0xFFCD during the 10 A pulses.
  - The value is a signed 19-bit number: `raw19 = ((I1&0x7FFF)<<4)|(I2&0xF)`, LSB 0.6 µV. ON ≈ -817 LSB ≈ -0.49 mV, which means about 49 µΩ if the pulse is 10 A [ANALYSIS].
  - ISENSE2 = 0x830x (gain ×256, no saturation). The coulomb counter agrees.
  - No AN/CELL/FAULT word steps. There is no suppression before or after a reset, or at 0 V vs 360 V.
- Plot: `analysis/dig6_isense_plot.png`.
- **Correction to §H.5:** the 16-bit Saleae view drops the 40-bit frame's CRC-8 (polynomial 0x2F; table at 0x801A5AAD). Count SCLKs per CS before assuming that a plain 16-bit replay is enough [ANALYSIS].
- **Correction to §B/§F:** 0x801AA820 and `FUN_8021841C`/`FUN_80218CDE` access **MSC0/MSC1** (0xF0002600/2700), not QSPI3/4 [ANALYSIS, strong]. The QSPI Spi driver is at `FUN_8021E136`/`8021DCC4`.
- **Firmware:** the BCC ISENSE decode and the ADC_CFG constants were not found in the image, so the ISENSE findings are capture-only. A TC275 DSADC application setup exists at `FUN_802A16E0`; its purpose is unknown [HYPOTHESIS].
