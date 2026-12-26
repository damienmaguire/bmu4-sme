/*
 * BMU4 Open-SBox — MC33664ATL1EG TPL Bridge Driver (SPI1 TX + SPI2 DMA RX)
 */
#include "tpl_mc33664.h"
#include "digio.h"
#include "hwdefs.h"
#include "hwinit.h"
#include <libopencm3/stm32/dma.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/spi.h>

/* NXP BCC CRC-8 lookup table: polynomial 0x2F, initial value 0x42.
 * Matches bcc_defs.h and the BMU4 TC275 ROM table @ 0x801A5AAD.
 */
static const uint8_t s_bccCrcTable[256] = {
    0x00U, 0x2fU, 0x5eU, 0x71U, 0xbcU, 0x93U, 0xe2U, 0xcdU,
    0x57U, 0x78U, 0x09U, 0x26U, 0xebU, 0xc4U, 0xb5U, 0x9aU,
    0xaeU, 0x81U, 0xf0U, 0xdfU, 0x12U, 0x3dU, 0x4cU, 0x63U,
    0xf9U, 0xd6U, 0xa7U, 0x88U, 0x45U, 0x6aU, 0x1bU, 0x34U,
    0x73U, 0x5cU, 0x2dU, 0x02U, 0xcfU, 0xe0U, 0x91U, 0xbeU,
    0x24U, 0x0bU, 0x7aU, 0x55U, 0x98U, 0xb7U, 0xc6U, 0xe9U,
    0xddU, 0xf2U, 0x83U, 0xacU, 0x61U, 0x4eU, 0x3fU, 0x10U,
    0x8aU, 0xa5U, 0xd4U, 0xfbU, 0x36U, 0x19U, 0x68U, 0x47U,
    0xe6U, 0xc9U, 0xb8U, 0x97U, 0x5aU, 0x75U, 0x04U, 0x2bU,
    0xb1U, 0x9eU, 0xefU, 0xc0U, 0x0dU, 0x22U, 0x53U, 0x7cU,
    0x48U, 0x67U, 0x16U, 0x39U, 0xf4U, 0xdbU, 0xaaU, 0x85U,
    0x1fU, 0x30U, 0x41U, 0x6eU, 0xa3U, 0x8cU, 0xfdU, 0xd2U,
    0x95U, 0xbaU, 0xcbU, 0xe4U, 0x29U, 0x06U, 0x77U, 0x58U,
    0xc2U, 0xedU, 0x9cU, 0xb3U, 0x7eU, 0x51U, 0x20U, 0x0fU,
    0x3bU, 0x14U, 0x65U, 0x4aU, 0x87U, 0xa8U, 0xd9U, 0xf6U,
    0x6cU, 0x43U, 0x32U, 0x1dU, 0xd0U, 0xffU, 0x8eU, 0xa1U,
    0xe3U, 0xccU, 0xbdU, 0x92U, 0x5fU, 0x70U, 0x01U, 0x2eU,
    0xb4U, 0x9bU, 0xeaU, 0xc5U, 0x08U, 0x27U, 0x56U, 0x79U,
    0x4dU, 0x62U, 0x13U, 0x3cU, 0xf1U, 0xdeU, 0xafU, 0x80U,
    0x1aU, 0x35U, 0x44U, 0x6bU, 0xa6U, 0x89U, 0xf8U, 0xd7U,
    0x90U, 0xbfU, 0xceU, 0xe1U, 0x2cU, 0x03U, 0x72U, 0x5dU,
    0xc7U, 0xe8U, 0x99U, 0xb6U, 0x7bU, 0x54U, 0x25U, 0x0aU,
    0x3eU, 0x11U, 0x60U, 0x4fU, 0x82U, 0xadU, 0xdcU, 0xf3U,
    0x69U, 0x46U, 0x37U, 0x18U, 0xd5U, 0xfaU, 0x8bU, 0xa4U,
    0x05U, 0x2aU, 0x5bU, 0x74U, 0xb9U, 0x96U, 0xe7U, 0xc8U,
    0x52U, 0x7dU, 0x0cU, 0x23U, 0xeeU, 0xc1U, 0xb0U, 0x9fU,
    0xabU, 0x84U, 0xf5U, 0xdaU, 0x17U, 0x38U, 0x49U, 0x66U,
    0xfcU, 0xd3U, 0xa2U, 0x8dU, 0x40U, 0x6fU, 0x1eU, 0x31U,
    0x76U, 0x59U, 0x28U, 0x07U, 0xcaU, 0xe5U, 0x94U, 0xbbU,
    0x21U, 0x0eU, 0x7fU, 0x50U, 0x9dU, 0xb2U, 0xc3U, 0xecU,
    0xd8U, 0xf7U, 0x86U, 0xa9U, 0x64U, 0x4bU, 0x3aU, 0x15U,
    0x8fU, 0xa0U, 0xd1U, 0xfeU, 0x33U, 0x1cU, 0x6dU, 0x42U
};

uint8_t TplMc33664::CalcCrc8(const uint8_t frame[4]) {
    uint8_t crc = 0x42U;
    for (uint8_t i = 0; i < 4U; i++) {
        crc = s_bccCrcTable[crc ^ frame[i]];
    }
    return crc;
}

void TplMc33664::PackFrame(uint8_t out[BCC_FRAME_BYTES],
                           uint16_t data,
                           uint8_t regAddr,
                           uint8_t cid,
                           uint8_t msgCnt2Bit,
                           uint8_t cmd) {
    out[BCC_IDX_DATA_H]  = static_cast<uint8_t>(data >> 8);
    out[BCC_IDX_DATA_L]  = static_cast<uint8_t>(data & 0xFFU);
    out[BCC_IDX_ADDR]    = static_cast<uint8_t>(regAddr & 0x7FU);
    out[BCC_IDX_CID_CMD] = static_cast<uint8_t>(
        ((cid & 0x0FU) << 4) |
        ((msgCnt2Bit & 0x03U) << 2) |
        (cmd & 0x03U)
    );
    out[BCC_IDX_CRC]     = CalcCrc8(out);
}

bool TplMc33664::UnpackFrame(const uint8_t in[BCC_FRAME_BYTES], BccRxFrame &out) {
    uint8_t expectedCrc = CalcCrc8(in);
    out.crcOk    = (expectedCrc == in[BCC_IDX_CRC]);
    out.data     = static_cast<uint16_t>((static_cast<uint16_t>(in[BCC_IDX_DATA_H]) << 8) |
                                          static_cast<uint16_t>(in[BCC_IDX_DATA_L]));
    out.addr     = static_cast<uint8_t>(in[BCC_IDX_ADDR] & 0x7FU);
    out.cid      = static_cast<uint8_t>((in[BCC_IDX_CID_CMD] >> 4) & 0x0FU);
    out.tagOrCnt = static_cast<uint8_t>(in[BCC_IDX_CID_CMD] & 0x0FU);
    return out.crcOk;
}

void TplMc33664::Init() {
    /* Idle CSB_TX high, MC33664 disabled until WakeUp() */
    DigIo::tpl_csb_tx.Set();
    DigIo::tpl_en.Clear();

    /* --- SPI1: Master TX (PA5 SCLK_TX, PA7 DATA_TX; PA4 CSB_TX is DigIo) --- */
    gpio_set_mode(TPL_TX_PORT, GPIO_MODE_OUTPUT_50_MHZ,
                  GPIO_CNF_OUTPUT_ALTFN_PUSHPULL,
                  TPL_TX_SCK_PIN | TPL_TX_MOSI_PIN);

    spi_reset(TPL_TX_SPI);
    /* APB2 = 72 MHz, /64 = 1.125 MHz (MC33664 SCLK_TX spec: 0.5..2.0 MHz).
     * Mode 1: CPOL=0, CPHA=1 (sample on falling edge), 8-bit, MSB first.
     * Software NSS management (SSM=1, SSI=1) so PA4 stays a plain GPIO.
     */
    spi_init_master(TPL_TX_SPI,
                    SPI_CR1_BAUDRATE_FPCLK_DIV_64,
                    SPI_CR1_CPOL_CLK_TO_0_WHEN_IDLE,
                    SPI_CR1_CPHA_CLK_TRANSITION_2,
                    SPI_CR1_DFF_8BIT,
                    SPI_CR1_MSBFIRST);
    spi_enable_software_slave_management(TPL_TX_SPI);
    spi_set_nss_high(TPL_TX_SPI);
    spi_enable(TPL_TX_SPI);

    /* --- SPI2: Slave RX (PB12 CSB_RX NSS, PB13 SCLK_RX, PB15 DATA_RX MOSI) --- */
    gpio_set_mode(TPL_RX_PORT, GPIO_MODE_INPUT,
                  GPIO_CNF_INPUT_FLOAT,
                  TPL_RX_CSB_PIN | TPL_RX_SCK_PIN | TPL_RX_DATA_PIN);

    spi_reset(TPL_RX_SPI);
    /* Slave mode, hardware NSS (SSM=0), Mode 1 (CPOL=0, CPHA=1), 8-bit, MSB first.
     * We leave SPI2 disabled until ArmRxDma() is called for each transaction.
     */
    SPI_CR1(TPL_RX_SPI) = SPI_CR1_CPOL_CLK_TO_0_WHEN_IDLE |
                          SPI_CR1_CPHA_CLK_TRANSITION_2 |
                          SPI_CR1_DFF_8BIT |
                          SPI_CR1_MSBFIRST;
    SPI_CR2(TPL_RX_SPI) = SPI_CR2_RXDMAEN;

    DisarmRxDma();
}

void TplMc33664::WakeUp() {
    /* 1. Enable MC33664 transceiver (EN high) and wait t_EN (~100 us) */
    DigIo::tpl_csb_tx.Set();
    DigIo::tpl_en.Set();
    delay_us(150);

    /* 2. First CSB_TX wake pulse (~25 us low) to wake MC33664 + first AFE */
    DigIo::tpl_csb_tx.Clear();
    delay_us(25);
    DigIo::tpl_csb_tx.Set();

    /* 3. Inter-pulse delay (~600 us) for daisy-chain wake propagation */
    delay_us(600);

    /* 4. Second CSB_TX wake pulse (~25 us low) to wake MC33772B nodes */
    DigIo::tpl_csb_tx.Clear();
    delay_us(25);
    DigIo::tpl_csb_tx.Set();

    /* 5. Settle time (~1000 us) before first TPL frame */
    delay_us(1000);
}

void TplMc33664::Sleep() {
    DisarmRxDma();
    DigIo::tpl_csb_tx.Set();
    DigIo::tpl_en.Clear();
}

void TplMc33664::DisarmRxDma() {
    /* Disable SPI2 first, then DMA1 Ch4, so no stray clock writes to rxBuf */
    spi_disable(TPL_RX_SPI);
    dma_disable_channel(TPL_RX_DMA, TPL_RX_DMA_CH);

    /* Clear any pending RXNE / OVR flags by reading DR then SR */
    volatile uint32_t dummy = SPI_DR(TPL_RX_SPI);
    dummy = SPI_SR(TPL_RX_SPI);
    (void)dummy;

    dma_clear_interrupt_flags(TPL_RX_DMA, TPL_RX_DMA_CH, DMA_FLAGS);
    rxExpectedBytes = 0;
}

void TplMc33664::ArmRxDma(uint16_t numBytes) {
    DisarmRxDma();

    if (numBytes == 0 || numBytes > sizeof(rxBuf)) {
        return;
    }
    rxExpectedBytes = numBytes;

    dma_channel_reset(TPL_RX_DMA, TPL_RX_DMA_CH);
    dma_set_peripheral_address(TPL_RX_DMA, TPL_RX_DMA_CH,
                               reinterpret_cast<uint32_t>(&SPI_DR(TPL_RX_SPI)));
    dma_set_memory_address(TPL_RX_DMA, TPL_RX_DMA_CH,
                           reinterpret_cast<uint32_t>(rxBuf));
    dma_set_number_of_data(TPL_RX_DMA, TPL_RX_DMA_CH, numBytes);
    dma_set_read_from_peripheral(TPL_RX_DMA, TPL_RX_DMA_CH);
    dma_enable_memory_increment_mode(TPL_RX_DMA, TPL_RX_DMA_CH);
    dma_set_peripheral_size(TPL_RX_DMA, TPL_RX_DMA_CH, DMA_CCR_PSIZE_8BIT);
    dma_set_memory_size(TPL_RX_DMA, TPL_RX_DMA_CH, DMA_CCR_MSIZE_8BIT);
    dma_set_priority(TPL_RX_DMA, TPL_RX_DMA_CH, DMA_CCR_PL_HIGH);

    /* Enable DMA before enabling SPI2 so the very first RX byte is captured */
    dma_enable_channel(TPL_RX_DMA, TPL_RX_DMA_CH);
    spi_enable(TPL_RX_SPI);
}

uint16_t TplMc33664::RxBytesReceived() const {
    uint16_t remaining = static_cast<uint16_t>(
        dma_get_number_of_data(TPL_RX_DMA, TPL_RX_DMA_CH)
    );
    if (remaining >= rxExpectedBytes) {
        return 0;
    }
    return static_cast<uint16_t>(rxExpectedBytes - remaining);
}

void TplMc33664::SendFrameSpi1(const uint8_t frame[BCC_FRAME_BYTES]) {
    /* Assert CSB_TX low, allow MC33664 setup time (~1 us) */
    DigIo::tpl_csb_tx.Clear();
    delay_us(1);

    for (uint8_t i = 0; i < BCC_FRAME_BYTES; i++) {
        while ((SPI_SR(TPL_TX_SPI) & SPI_SR_TXE) == 0U) {
            /* wait for TX buffer empty */
        }
        SPI_DR(TPL_TX_SPI) = frame[i];
    }

    /* Wait until the last bit has clocked out (BSY == 0) before raising CSB_TX */
    while ((SPI_SR(TPL_TX_SPI) & SPI_SR_BSY) != 0U) {
        /* wait */
    }
    /* Drain any dummy RX byte in SPI1 DR to keep OVR clean */
    volatile uint32_t dummy = SPI_DR(TPL_TX_SPI);
    (void)dummy;

    delay_us(1);
    DigIo::tpl_csb_tx.Set();
}

bool TplMc33664::GlobalWriteReg(uint8_t regAddr, uint16_t value) {
    uint8_t tx[BCC_FRAME_BYTES];
    PackFrame(tx, value, regAddr, 0U, rollingCnt, BCC_CMD_GLOB_WRITE);
    rollingCnt = static_cast<uint8_t>((rollingCnt + 1U) & 0x03U);

    DisarmRxDma();
    SendFrameSpi1(tx);
    /* Short inter-frame guard time for TPL propagation */
    delay_us(20);
    return true;
}

bool TplMc33664::WriteReg(uint8_t cid, uint8_t regAddr, uint16_t value, bool expectReply) {
    uint8_t tx[BCC_FRAME_BYTES];
    PackFrame(tx, value, regAddr, cid, rollingCnt, BCC_CMD_WRITE);
    rollingCnt = static_cast<uint8_t>((rollingCnt + 1U) & 0x03U);

    if (expectReply) {
        ArmRxDma(BCC_FRAME_BYTES);
    } else {
        DisarmRxDma();
    }

    SendFrameSpi1(tx);

    if (!expectReply) {
        delay_us(30);
        return true;
    }

    uint32_t startUs = micros();
    while (RxBytesReceived() < BCC_FRAME_BYTES) {
        if ((micros() - startUs) > 1000U) {
            DisarmRxDma();
            errCount++;
            return false;
        }
    }

    BccRxFrame rx{};
    bool crcOk = UnpackFrame(rxBuf, rx);
    DisarmRxDma();

    if (!crcOk) {
        crcErrCount++;
        errCount++;
        return false;
    }
    okCount++;
    return true;
}

bool TplMc33664::ReadRegs(uint8_t cid, uint8_t startReg, uint8_t count,
                          uint16_t *outValues, uint32_t timeoutUs) {
    if (count == 0U || count > TPL_MAX_BURST_REGS || outValues == nullptr) {
        return false;
    }

    uint16_t expectedBytes = static_cast<uint16_t>(count * BCC_FRAME_BYTES);
    uint8_t tx[BCC_FRAME_BYTES];
    /* For a BCC READ request, the 16-bit DATA field carries the register count */
    PackFrame(tx, static_cast<uint16_t>(count), startReg, cid, rollingCnt, BCC_CMD_READ);
    rollingCnt = static_cast<uint8_t>((rollingCnt + 1U) & 0x03U);

    /* Arm SPI2 + DMA1 Ch4 BEFORE sending the TX request so we never miss a reply */
    ArmRxDma(expectedBytes);
    SendFrameSpi1(tx);

    uint32_t startUs = micros();
    while (RxBytesReceived() < expectedBytes) {
        if ((micros() - startUs) > timeoutUs) {
            /* Timeout: disarm & flush SPI2 so the next transaction starts byte-aligned */
            DisarmRxDma();
            errCount++;
            return false;
        }
    }

    /* Validate CRC and extract every 16-bit register word */
    bool allOk = true;
    for (uint8_t i = 0; i < count; i++) {
        BccRxFrame rx{};
        if (!UnpackFrame(&rxBuf[i * BCC_FRAME_BYTES], rx)) {
            crcErrCount++;
            allOk = false;
        }
        outValues[i] = rx.data;
    }

    DisarmRxDma();

    if (allOk) {
        okCount++;
    } else {
        errCount++;
    }
    return allOk;
}
