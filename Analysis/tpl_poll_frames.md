# BMU4 TPL poll frame catalog (from Saleae Decode11)

Framing [CONFIRMED] from Saleae + NXP MC33772B register map:
- READ:  word0 = register count, word1 = (start_reg << 8) | tag
- WRITE: word0 = data value,   word1 = (reg << 8) | tag
- Reply status words have bit15 set; paired with data words on RX SPI
- Tag low-nibble cycles 1,5,9,D (and with high nibble 1/2): 0x11,0x15,0x19,0x1D,0x21,0x25,0x29,0x2D

## Steady-state READ requests (exact hex)

| count | word1 example | start reg | NXP name | role |
|---|---|---|---|---|
| `0x0004` | `0x031D` (tag varies) | `0x03` | SYS_CFG1 | I_MEAS_EN is bit9 (0x0200); also SYS_CFG2/SYS_DIAG/ADC_CFG when count=4 |
| `0x0001` | `0x1D11` (tag varies) | `0x1D` | GPIO_CFG1 | precision GPIO config (pyro/reed/sense routing) |
| `0x0003` | `0x2415` (tag varies) | `0x24` | FAULT1_STATUS | count=3 covers FAULT1/2/3 |
| `0x0005` | `0x2D19` (tag varies) | `0x2D` | CC_NB_SAMPLES | count=5 covers CC_NB_SAMPLES, COULOMB_CNT1/2, MEAS_ISENSE1/2 |
| `0x0006` | `0x3B1D` (tag varies) | `0x3B` | MEAS_CELLX_START | MC33772 cell meas start; 6 regs to 0x40; 0-cell part often 0x8000 |
| `0x000A` | `0x4111` (tag varies) | `0x41` | MEAS_ANX_START | AN6..AN0 + IC_TEMP + VBG = 10 regs through 0x4A |

## Observed WRITE examples (rare in Decode11; I_MEAS_EN never set)

| data | cmd | meaning |
|---|---|---|
| `0x0A01` | `0x03tt` | SYS_CFG1 write, bit9 I_MEAS_EN=0 [CONFIRMED Saleae] |
| `0x0801` / `0x0841` | `0x03tt` | other SYS_CFG1 values still with I_MEAS_EN=0 |
| `0x1551` / `0x0055` | `0x1Dtt` | GPIO_CFG1 writes |
| `0x0C3F`..`0xFC3F` | `0x06tt` | periodic ADC_CFG refresh (~10 ms), high nibble counter |
| `0x0000` | `0x24/25/26tt` | clear FAULT1/2/3 |
| multi | `0x0A01,0x0303, 0x0300,0x0407, 0x04BF,0x060B, ...` | burst config write |