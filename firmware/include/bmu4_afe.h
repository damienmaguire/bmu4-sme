/*
 * BMU4 Open-SBox — Dual MC33772BTC0AE AFE State Machine & Measurement Decoder
 *
 * Plain-English overview:
 *   The BMW BMU4 bottom sensor board carries two MC33772B AFEs on a single
 *   TPL daisy chain (CID 1 and CID 2). Both AFEs measure the same main shunt
 *   via their 19-bit ISENSE ADC, plus 7 analogue inputs (AN0..AN6) for pack
 *   voltage, post-contactor link voltage, DC inlet/CP, and NTC temperatures.
 *
 *   This module:
 *     1. Wakes the chain and assigns CID 1 (with BUS_SW closed) and CID 2.
 *     2. Writes the OEM-verified BMU4 configuration (SYS_CFG1 = 0x0A01 with
 *        I_MEAS_EN set, SYS_CFG2 = 0x0300, ADC_CFG = 0x04BF,
 *        ADC2_OFFSET_COMP = 0x4000, GPIO_CFG1 = 0x1551 on CID1 / 0x0055 on
 *        CID2) and clears startup fault latches.
 *     3. Runs a 10 ms steady-state poll loop (global ADC_CFG SOC trigger
 *        0x?C3F + the 6 confirmed BMU4 read blocks: 0x03x4, 0x1Dx1, 0x24x3,
 *        0x2Dx5, 0x3Bx6, 0x41x10).
 *     4. Decodes signed 19-bit ISENSE (0.6 uV/LSB) and AN0..AN6 voltages
 *        using live-tunable libopeninv parameters.
 */
#ifndef BMU4_AFE_H_INCLUDED
#define BMU4_AFE_H_INCLUDED

#include <stdint.h>
#include "tpl_mc33664.h"

/* MC33772B Register Addresses (from NXP bcc_mc3377x.h) */
#define MC33772_REG_INIT              0x01U
#define MC33772_REG_SYS_CFG_GLOBAL    0x02U
#define MC33772_REG_SYS_CFG1          0x03U
#define MC33772_REG_SYS_CFG2          0x04U
#define MC33772_REG_SYS_DIAG          0x05U
#define MC33772_REG_ADC_CFG           0x06U
#define MC33772_REG_ADC2_OFFSET_COMP  0x07U
#define MC33772_REG_GPIO_CFG1         0x1DU
#define MC33772_REG_FAULT1_STATUS     0x24U
#define MC33772_REG_FAULT2_STATUS     0x25U
#define MC33772_REG_FAULT3_STATUS     0x26U
#define MC33772_REG_CC_NB_SAMPLES     0x2DU
#define MC33772_REG_COULOMB_CNT1      0x2EU
#define MC33772_REG_COULOMB_CNT2      0x2FU
#define MC33772_REG_MEAS_ISENSE1      0x30U
#define MC33772_REG_MEAS_ISENSE2      0x31U
#define MC33772_REG_MEAS_CELL_START   0x3BU /* 6 regs: 0x3B..0x40 */
#define MC33772_REG_MEAS_AN_START     0x41U /* 10 regs: AN6..AN0, IC_TEMP, VBG1A, VBG1B */

/* INIT register bit for closing the TPL daisy-chain bus switch to reach CID2 */
#define MC33772_INIT_BUS_SW_EN        0x0010U

enum class AfeState : uint8_t {
    OFF   = 0,
    WAKE  = 1,
    INIT  = 2,
    RUN   = 3,
    FAULT = 4
};

struct AfeNodeData {
    uint16_t sysCfg[4];       /* 0x03..0x06 */
    uint16_t gpioCfg1;        /* 0x1D */
    uint16_t fault[3];        /* 0x24..0x26 */
    uint16_t ccNbSamples;     /* 0x2D */
    uint16_t coulombCnt1;     /* 0x2E */
    uint16_t coulombCnt2;     /* 0x2F */
    uint16_t measIsense1;     /* 0x30 */
    uint16_t measIsense2;     /* 0x31 */
    uint16_t measCell[6];     /* 0x3B..0x40 */
    uint16_t measAn[7];       /* AN0..AN6 (unpacked in AN0..AN6 order) */
    uint16_t measIcTemp;      /* 0x48 */
    uint16_t measVbg1A;       /* 0x49 */
    uint16_t measVbg1B;       /* 0x4A */

    int32_t  isenseRaw19;     /* Signed 19-bit current raw value (0.6 uV/LSB) */
    uint16_t pgaGain;         /* 4, 16, 64, or 256 */
    float    anPinMv[7];      /* AN0..AN6 voltage at AFE pin in mV */
    float    icTempDegC;      /* IC die temperature in degC */
    bool     valid;
};

class Bmu4Afe {
public:
    void Init(TplMc33664 *tplDriver);

    /* Call every 10 ms from the libopeninv scheduler */
    void Task10Ms();

    /* Latest calibrated measurements for SBox CAN & telemetry */
    int32_t  GetCurrentMa() const   { return currentMa; }
    int32_t  GetPackVoltMv() const  { return packVoltMv; }
    int32_t  GetLinkVoltMv() const  { return linkVoltMv; }
    int32_t  GetDcInVoltMv() const  { return dcInVoltMv; }

    /* True when TPL comms are healthy and recent within TplTimeoutMs */
    bool     IsCommsOk() const;
    AfeState GetState() const       { return state; }

    /* Helper: sign-extend 19-bit ISENSE pair into signed 32-bit integer */
    static int32_t DecodeIsense19(uint16_t isense1, uint16_t isense2);

private:
    bool InitChain();
    bool PollNode(uint8_t cid, AfeNodeData &node);
    void ComputeMeasurements();
    void PublishParams();
    float GetAnPinMvByIndex(int idx) const;

    TplMc33664 *tpl = nullptr;
    AfeState    state = AfeState::WAKE;
    AfeNodeData cid1{};
    AfeNodeData cid2{};

    uint8_t  adcTagId = 0;          /* 0..15 high nibble in 0x?C3F ADC_CFG write */
    uint32_t msSinceGoodPoll = 0;   /* incremented by 10 ms each tick without valid reply */
    uint32_t retryTimerMs = 0;

    int32_t  currentMa = 0;
    int32_t  packVoltMv = 0;
    int32_t  linkVoltMv = 0;
    int32_t  dcInVoltMv = 0;
};

#endif /* BMU4_AFE_H_INCLUDED */
