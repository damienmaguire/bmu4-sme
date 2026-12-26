# Dig6: shunt current pulses vs MC33772B ISENSE / COULOMB words

Inputs:
- `logs/Decode6_10Apulses.csv`: TX+RX, no HV, 10 A pulses.
- `logs/Decode12_360vbatt10Apulses.csv`: TX+RX, 360 V, 10 A pulses.
- Decode5 and Decode11 are the TX-only views of the same two runs.
- Firmware: `swfl_0000c16c_80190100_009.bin` (Ghidra `ghidra_proj/bmu4_c16c`).

Plot: `analysis/dig6_isense_plot.png`. Scratch scripts are in `analysis/dig6/`: `parse.py`, `ts.py`, `per.py`, `edge.py`, `plot.py`, plus `gh.sh` and the Ghidra scripts `Dig6_*.java`.

Labels:
- **[CONFIRMED]** = seen directly in the capture or the firmware.
- **[ANALYSIS]** = inferred from the datasheet/header plus evidence.
- **[HYPOTHESIS]** = not yet proven.
- Every finding is also tagged *capture-only* or *firmware-confirmed*.

---

## 0. Short answer

**The current measurement works.** Both AFEs (CID1 and CID2) measure every pulse in both runs.
- While current flows, MEAS_ISENSE1 reads **0xFFCC/0xFFCD**.
- With no current it reads **0x8000 or 0xFFFF**.

Bit 15 of ISENSE1 is only the data-ready flag. Bits 14:0, together with the low nibble of ISENSE2, form a **signed 19-bit number**:
- 0x8000 = "ready, about 0".
- 0xFFFF = "ready, -1".
- 0xFFCC = "ready, about -830 LSB, about -0.49 mV".

The coulomb counter (0x2D-0x2F) agrees on its own. No other register follows the pulses. [CONFIRMED, capture-only]

## 1. Frame decode used (recap)

**Request words** (Saleae 16-bit):
- word0 = data.
- word1 = `reg<<8 | CID<<4 | cnt<<2 | cmd`, where cmd 1 = read, 2 = write, 3 = global write.

**Reply status** = `0x8000 | reg<<8 | CID<<4 | nibble`. For tagged registers (05, 24-26, 2D-32, 3A-4A) the nibble is the ADC_CFG TAG_ID. [CONFIRMED, capture]

**CRC:** the 8-bit CRC (polynomial 0x2F) of each 40-bit frame does not appear in the 16-bit view. Most likely the 16-bit decoder dropped it. [ANALYSIS]
- The firmware holds the AUTOSAR CRC8H2F table (polynomial 0x2F) at **0x801A5AAD**, followed directly by the CRC8 (polynomial 0x1D) table at **0x801A5BAD**. [CONFIRMED, firmware; no xrefs resolved]
- **Correction to BMU4_SENSE_LINK §H.5:** do not assume the 16-bit words alone are enough on the wire. Count SCLKs per CS on the scope: 40 clocks means the STM32 must add the CRC.

## 2. Q1: per-CID time series (both runs)

Each register is polled once per 10 ms cycle (ADC_CFG on CID1 up to 5 times while waiting for EOC). Sample counts per register are about 2969 (Decode6) and 2953 (Decode12).

| Reg | CID1 | CID2 | Behaviour |
|---|---|---|---|
| 0x30 MEAS_ISENSE1 | 0xFFCC 1148, 0xFFFF 826, 0xFFCD 540, 0x8000 410 (Decode6) | 0xFFCD 874, 0xFFCC 812, 0xFFFF 651, 0x8000 589 | **Tracks the pulses** |
| 0x31 MEAS_ISENSE2 | always 0x830x | always 0x830x | Ready, PGA ×256, no saturation, no gain change |
| 0x2D CC_NB_SAMPLES | +≈266 per 10 ms (≈26.6 kS/s); wraps every ≈2.47 s | same | Free-running |
| 0x2E/0x2F COULOMB_CNT1/2 | Slope steps with the pulses | same | **Tracks the pulses** |
| 0x24 FAULT1 | 0x0048 (AN_OT, I2C_ERR) | 0x004C (+AN_UT) | Constant; IS_OL = IS_OC = 0 |
| 0x25 FAULT2 | 0x0040 (AN_OPEN) | 0x0040 | Constant |
| 0x26 FAULT3 | 0x0000 → 0x8000 (CC_OVR) at 2.590 s | → 0x8000 at 2.571 s | Sets at the first NB_SAMPLES wrap; harmless |
| 0x03 SYS_CFG1 | 0x0A01 (I_MEAS_EN = 1) | 0x0A01 | Constant |
| 0x06 ADC_CFG | Read 0x?F3F / 0x?73F | 0x?73F | Tag cycles 0-F |

**Statistics of the 19-bit ISENSE value** (LSB = 0.6 µV). Pulses ON was taken as < -700 LSB, OFF as > -50 LSB.

| Run / CID | ON mean (sd), n | OFF mean (sd), n |
|---|---|---|
| Decode6 CID1 | -818.1 (6.3), 1701 | -2.4 (4.7), 1244 |
| Decode6 CID2 | -816.0 (6.4), 1701 | -0.9 (4.7), 1244 |
| Decode12 CID1 | -817.6 (11.3), 444 | -2.9 (4.4), 2495 |
| Decode12 CID2 | -815.9 (10.7), 444 | -2.3 (4.4), 2495 |

- -817 LSB ≈ **-0.490 mV** across ISENSE+/-. If the pulse is 10 A, the shunt is ≈ **49 µΩ** [ANALYSIS]. The sign is negative for this current direction.
- CID1 vs CID2 correlation is 0.9998 (Decode6) and 0.9996 (Decode12). Both AFEs see the same shunt. [CONFIRMED, capture]

**Pulse edges, Decode6** (≈1.0 s on, ≈1.6 s period, both CIDs):
- ON: 2.551, 4.131, 5.751, 7.371, 8.871, 10.461, 12.112, 13.562, 15.172, 16.832, 18.492, 20.439, 22.05, 23.72, 24.75, 25.41, 27.05, 28.65 s
- OFF: 3.541, 5.191, 6.801, 8.291, 9.931, 11.501, 13.042, 14.602, 16.232, 17.832, 19.759, 21.45, 23.05, 24.74, 24.76, 26.4, 28.04, 29.61 s

**Pulse edges, Decode12** (pulses only between 10.99 and 20.41 s, irregular):
- ON: 10.986, 11.936, 12.116, 12.776, 12.826, 13.726, 14.686, 15.576, 16.666, 17.696, 19.246 s
- OFF: 11.446, 12.056, 12.297, 12.816, 13.226, 14.206, 15.136, 16.086, 17.036, 17.986, 20.407 s

**Coulomb counter:** dQ/dN per poll (ΔCOULOMB / ΔNB_SAMPLES) plateaus at ≈ -816 LSB while ON and ≈ 0 while OFF, matching ISENSE. The step tests on ±0.3 s windows around each edge give -770 (t = -17, Decode6) and -624 (t = -6.9, Decode12); these are lower only because the windows include samples taken during the transition. [CONFIRMED, capture]

**Periodicity / correlation check on every polled reply word.** I ran an edge-locked step test and a global correlation on all of these:
- MEAS_CELL 0x3B-0x40, MEAS_AN 0x41-0x4A, FAULT1-3, SYS_CFG1/2, SYS_DIAG, GPIO_CFG1, ADC_CFG, ADC2_OFFSET_COMP and 0x26/0x47/0x48.

No word except ISENSE and COULOMB shows a step (all |t| < 3.3). One marginal hit (CID2 0x3B, +0.67 LSB, t = 3.3) is most likely chance among ≈50 words tested. The global correlations on 0x26/0x47/0x48 come from slow drift or the NB-wrap. [CONFIRMED, capture]

This explains the owner's observation: there is no step in the analog words because the current is in ISENSE, not in AN.

## 3. Q2: ISENSE bit fields (bcc_mc3377x.h l.1138-1175)

**MEAS_ISENSE1 (0x30):**
- b15 = DATA_RDY.
- b14:0 = MEAS_I[18:4].

**MEAS_ISENSE2 (0x31):**
- b15 = DATA_RDY.
- b9:8 = PGA_GAIN (0 = 4, 1 = 16, 2 = 64, 3 = 256).
- b7 = ADC2_SAT.
- b6 = PGA_GCHANGE.
- b3:0 = MEAS_I[3:0].

**Formula:**
```
raw19 = ((I1 & 0x7FFF) << 4) | (I2 & 0xF);  if (raw19 & 0x40000) raw19 -= 0x80000;
V_shunt[µV] = raw19 * 0.6
```

What the common words mean:
- **0x8000** = DATA_RDY = 1, MEAS_I[18:4] = 0, so the value is 0..+15 LSB (0 to +9 µV). This is a *valid zero-current reading*, not a stuck or invalid value.
- 0xFFFF means -16..-1 LSB.
- 0xFFCC/0xFFCD means about -830 LSB.
- ISENSE2 0x830x = ready, gain ×256, no saturation, no gain change.

[CONFIRMED by the header; the decode was applied to the capture]

## 4. Q3: ADC_CFG, FAULT and open-load configuration

**ADC_CFG (0x06):**

| Value | Meaning | Status |
|---|---|---|
| Init write **0x04BF** | PGA auto (4), **CC_RST = 1**, ADC1_A/ADC1_B/ADC2 at 16-bit (0x3F), SOC = 0 | |
| Cyclic global write **0x?C3F** (tt = 03/07/0B/0F) | TAG_ID = high nibble, **SOC = 1**, PGA auto, CC_RST = 0, 16-bit | [CONFIRMED, capture] |
| Readback CID1 0x?F3F / 0x?73F; CID2 0x?73F | b11 = EOC_N (1 = still converting). CID1 is polled up to 5 times per cycle until EOC. PGA field reads 7 (auto/readback). | [ANALYSIS] |

**ADC2_OFFSET_COMP (0x07) = 0x4000:** FREE_CNT = 1 (counter rolls over), CC_RST_CFG = 0 (no reset on read), offset 0. [CONFIRMED, capture]

**SYS_DIAG (0x05):**
- Written 0x0600 during the init diagnostics: ANX_OLDIAG and ISENSE_OL_DIAG (ISENSE pull-ups on).
- Then written 0x0000: I_MUX = 0 (real ISENSE pins), open-load diagnostic off.
- So the normal measurement is not muxed to a diagnostic source. [CONFIRMED, capture]

**Current-related FAULT bits:**
- FAULT1 IS_OL (b5) = 0 and IS_OC (b4) = 0 throughout.
- FAULT3 CC_OVR (b15) sets at the first sample-counter wrap. This is normal with FREE_CNT = 1; clear it, or ignore it.
- Power-up FAULT1 = C248/C244 (POR, RESET, COM_ERR).
- After a TC275 restart FAULT1 = 0648/064C (COM_LOSS, COM_ERR).
- AN_OT/AN_UT/AN_OPEN come from GPIO/AN channels, not from current.

## 5. Q4: before vs after reset, and no HV vs 360 V

**Decode6:**
- AFE power-up init at 0.002 s (CID assignment by INIT writes 0001/0002 to CID 0).
- Global SOFT_RST (SYS_CFG1 = 0x0010) at 0.049 s, then re-init at 0.057 s.
- TC275 restart: last poll 18.643 s, INIT 18.871 s (the AFEs kept their CIDs), polling resumes at 18.948 s.
- Pulses read the same before and after (-816 LSB). [CONFIRMED, capture]

**Decode12:**
- Two TC275 restarts: gap 4.652 → INIT 4.878 s, and 23.518 → INIT 23.744 s.
- Pulses only in the middle segment (10.99-20.41 s), with the same -816 LSB. [CONFIRMED, capture]

**After every restart:**
- The init re-sends 0x04BF (CC_RST), and NB_SAMPLES restarts at about 0x0150-0x0194.
- COM_STATUS (0x22/0x23) CRC-error count rises by 4 per restart:
  - CID1: 0x04 → 0x08 in Decode6; 0x8C → 0x90 in Decode12.
  - CID2: 0x02 → 0x06 and 0x8A → 0x8E.

**360 V vs no HV:** no difference in ISENSE (OFF offset ≈ -2 LSB in both). MEAS_AN values differ, as expected with HV present. [CONFIRMED, capture]

## 6. Firmware cross-check

Time-boxed. Each point is labelled.

| # | Question | Result | Label |
|---|---|---|---|
| F1 | Code that reads 0x30/0x31 and 0x2D-0x2F, and its scaling | **Not located.** There are no instruction immediates or aligned data for 0x0C3F, 0x04BF, 0x0841 or 0x1551. There is no (reg, count) poll table and no 19-bit sign-extend idiom. Candidates with `extr.u ..,#8,#2` (801FE6F6, 80248EE2, 8027E3B0, 8028D472) were decompiled: they are NVM/EVADC/DSADC MCAL helpers, not BCC. The functions with many register-like immediates (80289EE4, 803CED6E, …) turned out to be stack-offset noise. The BCC configuration is probably calibration data or built from bitfields at run time. | capture-only for every ISENSE/CC finding [ANALYSIS] |
| F2 | CID/tag used | Capture: CID1 and CID2 are both read, with tag = ADC_CFG TAG_ID. Firmware table not found. | capture-only |
| F3 | Invalid values / 0x8000 substitution | No code found that writes 0x8000 as a substitute ISENSE value. The 0x8000 constant appears in `FUN_8025759C` (it writes data word 0x8000 into its TX buffer), but that is a different SPI device (16-bit frames with parity, ID 'Z', command 0x3D01) — not the MC33772. | [ANALYSIS]; **the capture proves 0x8000 comes from the AFE itself** (it is in the RX reply) |
| F4 | ADC_CFG writes / SOC / CC_RST sequence | Capture: 04BF at init (CC_RST), then 0x?C3F each cycle (SOC, tag++), then EOC polling. Not found as firmware constants. | capture-only |
| F5 | Pyro/crash/PSS gating of current | No gating seen: ISENSE reads valid on this crashed unit with both pyros fired, before and after the TC275 restart. No firmware branch found. | capture-confirmed that it is **not** suppressed; firmware unknown |
| F6 | Other current source | The TC275 has a **DSADC** driver (MCAL, 0x80246xxx-0x80248xxx; DSADC_CLC 0xF0024000). It has an application-level setup at **`FUN_802A16E0`** (sets FCFGC bits 15:14 = 3 on a channel from `FUN_802462E8`, configures GTM outputs to 0x811 from calibration bytes 0x60004849-0x60004868; called from `FUN_802A1A64`). The EVADC is also used (`FUN_8028D472`, 0xF0020xxx). What these channels measure is not proven: it could be a second (e.g. Hall/ISO) current path or isolation measurement. | DSADC use firmware-confirmed; its purpose is [HYPOTHESIS] |
| F7 | SPI path | The generic AUTOSAR Spi driver on **QSPI0-3** (indexed from 0xF0001C00) is `FUN_8021E136` init, `8021E2E6`/`8021E3CC`/`8021E57A` HW access, and `8021DCC4` (transmit) / `8021D818` (status). Callers of `8021DCC4` include 8025AD48, 8021726A (used by 8025759C), 802A96FC, 802A9676, 8034D758 and 804063C8. | firmware-confirmed |
| F8 | **Correction** | The table at 0x801AA820 and `FUN_8021841C` → `FUN_80218CDE` access **MSC0/MSC1** (0xF0002600/0xF0002700, registers USCE/OCR/DSC/UD0-3 per the Ghidra tc29x pspec and the TC27x map), **not QSPI3/4**. The TC275 has no QSPI4. That path is probably the MSC link to smart high-side drivers, not the MC33664. The MC33664 is more likely served by the QSPI Spi driver (F7). | [ANALYSIS], strong |

Firmware outputs: `analysis/dig6/d1.txt`, `d2.txt`, `d3.txt` (decompiles), `qspi_xrefs.txt`, `qspi_tree.txt`, `dsadc_xrefs.txt`, `dsadc_tree.txt`, `ghidra_scalars.txt`.

## 7. Q5: verdict (ranked)

1. **[CONFIRMED, capture]** Both MC33772B AFEs measure the shunt correctly: about -0.49 mV per 10 A pulse, gain ×256, no saturation or open-load faults. "0x8000" is the valid zero-current reading.
2. **[CONFIRMED, capture]** It was misread because the value is a signed 19-bit number split over two registers. The ON state, 0xFFCC, is a negative number.
3. **[CONFIRMED, capture]** There is no pyro/PSS/reset suppression. ISENSE works before and after the TC275 restart, at 0 V and 360 V.
4. **[ANALYSIS]** If the pulse is 10 A, the shunt is about 49 µΩ. Verify on the bench.
5. **[ANALYSIS]** The wire frames are 40-bit with CRC-8 (polynomial 0x2F); the 16-bit decode hides the CRC.
6. **[HYPOTHESIS]** The OEM may also use a TC275 DSADC path for current or isolation (`FUN_802A16E0`). This is not needed for the open-SBox current reading.

## 8. Next bench measurements

1. Pass a known DC current (1 A, then 10 A) in each direction. Check that raw19 × 0.6 µV / I equals R_shunt, and check the sign.
2. Measure the shunt with a 4-wire milliohm meter, or by forcing current and reading mV. Expect about 49 µΩ.
3. Scope ISENSE+/- differentially: expect about 0.5 mV at 10 A, with a clean RC filter.
4. Count SCLK edges per CS on the MC33664 TX side: 40 clocks means CRC is needed; 48 also possible.
5. Integrate the coulomb counter over a long pulse train and compare it with the amp-seconds you applied.

## 9. STM32 register sequence to try (same as the OEM, made explicit)

```
INIT CID (0x01 <- CID) per node
SYS_CFG1 0x03 = 0x0A01            ; I_MEAS_EN
SYS_DIAG 0x05 = 0x0000            ; I_MUX = ISENSE pins, OL diag off
ADC2_OFFSET_COMP 0x07 = 0x4000    ; FREE_CNT, no reset on read
ADC_CFG 0x06 = 0x04BF             ; CC_RST, PGA auto, 16-bit
FAULT1/2/3 0x24-0x26 = 0x0000     ; clear (POR/CC_OVR)
loop 10 ms: global ADC_CFG = (tag<<12)|0x0C3F ; SOC
            poll ADC_CFG until bit11 (EOC_N) = 0
            read 0x2D-0x31 (NB, CNT1, CNT2, I1, I2) -> raw19, dQ/dN
```

Optional:
- Fix the PGA at ×256 with ADC_CFG = (tag<<12) | 0x0B3F (PGA = 3, SOC) to remove gain switching.
- Use 0x0C3F | 0x0080 once to reset the coulomb counter.
