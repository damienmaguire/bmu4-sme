/*
 * BMU4 Open-SBox — MC33664ATL1EG TPL Bridge Driver (SPI1 TX + SPI2 DMA RX)
 *
 * Plain-English overview:
 *   The MC33664 is a physical-layer bridge between the STM32 and the two
 *   MC33772B battery/sensor AFEs on the BMW BMU4 bottom sensor board.
 *   - To SEND a 40-bit (5-byte) BCC frame, the STM32 drives SPI1 as Master
 *     (PA4 CSB_TX, PA5 SCLK_TX @ 1.125 MHz, PA7 DATA_TX, CPOL=0 CPHA=1).
 *   - When an AFE replies, the MC33664 clocks the 40-bit reply frames back
 *     into SPI2 as Slave (PB12 CSB_RX, PB13 SCLK_RX @ ~2 MHz, PB15 DATA_RX,
 *     CPOL=0 CPHA=1). DMA1 Channel 4 captures every RX byte without CPU load.
 *
 *   Before every transaction we cleanly re-arm SPI2 + DMA1 Ch4 (disable SPI2,
 *   clear stale OVR/RXNE, reload CNDTR, re-enable SPI2) so a dropped reply or
 *   noise glitch can never cause permanent byte-slip on subsequent frames.
 */
#ifndef TPL_MC33664_H_INCLUDED
#define TPL_MC33664_H_INCLUDED

#include <stdint.h>
#include <stddef.h>

/* MC33772B 40-bit BCC frame byte indices (MSB first on the wire) */
#define BCC_FRAME_BYTES       5U
#define BCC_IDX_DATA_H        0U
#define BCC_IDX_DATA_L        1U
#define BCC_IDX_ADDR          2U
#define BCC_IDX_CID_CMD       3U
#define BCC_IDX_CRC           4U

/* MC33772B 2-bit command codes in bits [1:0] of byte 3 (CID_CMD) */
#define BCC_CMD_NOOP          0x00U
#define BCC_CMD_READ          0x01U
#define BCC_CMD_WRITE         0x02U
#define BCC_CMD_GLOB_WRITE    0x03U

/* Maximum registers read in a single burst (0x41 x 10 is our largest poll) */
#define TPL_MAX_BURST_REGS    12U

struct BccRxFrame {
    uint16_t data;
    uint8_t  addr;      /* 7-bit register address */
    uint8_t  cid;       /* 4-bit cluster ID (bits 7..4 of byte 3) */
    uint8_t  tagOrCnt;  /* 4-bit TAG_ID or MSG_CNT (bits 3..0 of byte 3) */
    bool     crcOk;
};

class TplMc33664 {
public:
    /* Configure SPI1 (TX master), SPI2 (RX slave), DMA1 Ch4, EN/INTB GPIOs */
    void Init();

    /* Enable MC33664 (PB0 high) and send the standard dual-pulse TPL wake-up
     * sequence on CSB_TX (~25 us low, ~600 us high, ~25 us low, ~750 us settle). */
    void WakeUp();

    /* Put MC33664 into sleep (PB0 low) */
    void Sleep();

    /* Compute NXP BCC CRC-8 (polynomial 0x2F, init 0x42) over 4 frame bytes */
    static uint8_t CalcCrc8(const uint8_t frame[4]);

    /* Pack a 40-bit (5-byte) BCC TX frame */
    static void PackFrame(uint8_t out[BCC_FRAME_BYTES],
                          uint16_t data,
                          uint8_t regAddr,
                          uint8_t cid,
                          uint8_t msgCnt2Bit,
                          uint8_t cmd);

    /* Unpack a 40-bit (5-byte) BCC RX frame and validate its CRC-8 */
    static bool UnpackFrame(const uint8_t in[BCC_FRAME_BYTES], BccRxFrame &out);

    /* Write one 16-bit register to a specific CID (1..15) or CID 0 during INIT.
     * Note: MC33772B echoes/acknowledges single writes on TPL; we capture the
     * echo (if expected) with a short timeout and always leave RX clean. */
    bool WriteReg(uint8_t cid, uint8_t regAddr, uint16_t value, bool expectReply = false);

    /* Global write (CMD = 0x03, CID = 0) to all AFEs on the TPL daisy chain.
     * No reply is returned by the AFEs for global writes. */
    bool GlobalWriteReg(uint8_t regAddr, uint16_t value);

    /* Read 'count' consecutive registers starting at 'startReg' from 'cid'.
     * Fills 'outValues[0..count-1]' with the 16-bit register words.
     * Returns true if all 'count' frames arrived within timeout with valid CRC. */
    bool ReadRegs(uint8_t cid, uint8_t startReg, uint8_t count,
                  uint16_t *outValues, uint32_t timeoutUs = 2500U);

    /* Diagnostic counters */
    uint32_t GetOkCount() const  { return okCount; }
    uint32_t GetErrCount() const { return errCount; }
    uint32_t GetCrcErrors() const { return crcErrCount; }

private:
    void ArmRxDma(uint16_t numBytes);
    void DisarmRxDma();
    void SendFrameSpi1(const uint8_t frame[BCC_FRAME_BYTES]);
    uint16_t RxBytesReceived() const;

    uint8_t  rxBuf[TPL_MAX_BURST_REGS * BCC_FRAME_BYTES];
    uint16_t rxExpectedBytes = 0;
    uint8_t  rollingCnt = 0;
    uint32_t okCount = 0;
    uint32_t errCount = 0;
    uint32_t crcErrCount = 0;
};

#endif /* TPL_MC33664_H_INCLUDED */
