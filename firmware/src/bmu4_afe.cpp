/*
 * BMU4 Open-SBox — Dual MC33772BTC0AE AFE State Machine & Measurement Decoder
 */
#include "bmu4_afe.h"
#include "errormessage.h"
#include "hwinit.h"
#include "params.h"

/* MC33772B ANx resolution: 5.0 V / 32768 = 152.58789 uV/LSB = 0.15258789 mV/LSB */
static constexpr float MC33772_AN_MV_PER_LSB = 0.15258789f;

/* MC33772B IC temperature resolution: 0.032 degC/LSB, offset -273.15 degC */
static constexpr float MC33772_TEMP_C_PER_LSB = 0.032f;

/* MC33772B ISENSE resolution: 0.6 uV/LSB across the shunt */
static constexpr float MC33772_ISENSE_UV_PER_LSB = 0.6f;

void Bmu4Afe::Init(TplMc33664 *tplDriver) {
    tpl = tplDriver;
    state = AfeState::WAKE;
    adcTagId = 0;
    msSinceGoodPoll = 10000U;
    retryTimerMs = 0;
    cid1 = AfeNodeData{};
    cid2 = AfeNodeData{};
}

/* Decode MC33772B signed 19-bit ISENSE measurement:
 *   MEAS_ISENSE1 (0x30): bit 15 = DATA_RDY, bits 14..0 = MEAS_I[18:4]
 *   MEAS_ISENSE2 (0x31): bit 15 = DATA_RDY, bits 3..0  = MEAS_I[3:0]
 * Confirmed in /workspace/sp51/bmu4/analysis/dig6_shunt_pulses.md.
 */
int32_t Bmu4Afe::DecodeIsense19(uint16_t isense1, uint16_t isense2) {
    int32_t raw19 = static_cast<int32_t>(
        ((static_cast<uint32_t>(isense1 & 0x7FFFU)) << 4) |
        (static_cast<uint32_t>(isense2 & 0x000FU))
    );
    /* Sign-extend bit 18 (0x40000) to 32-bit signed integer */
    if ((raw19 & 0x40000) != 0) {
        raw19 -= 0x80000;
    }
    return raw19;
}

bool Bmu4Afe::IsCommsOk() const {
    uint32_t limitMs = static_cast<uint32_t>(Param::GetInt(Param::TplTimeoutMs));
    return (state == AfeState::RUN) && (msSinceGoodPoll <= limitMs);
}

bool Bmu4Afe::InitChain() {
    if (tpl == nullptr) {
        return false;
    }

    /* Step 1: Assign CID 1 to the first MC33772B and close its BUS_SW (bit 4)
     * so TPL traffic reaches the second MC33772B on the bottom sensor board.
     * During power-up both AFEs start at CID 0, with CID 1's BUS_SW open.
     */
    tpl->WriteReg(0U, MC33772_REG_INIT, static_cast<uint16_t>(0x0001U | MC33772_INIT_BUS_SW_EN), false);
    delay_us(200);

    /* Step 2: Assign CID 2 to the second MC33772B (still at CID 0) */
    tpl->WriteReg(0U, MC33772_REG_INIT, 0x0002U, false);
    delay_us(200);

    /* Step 3: Write the OEM BMU4 configuration verified from Saleae Decode11/12:
     *   SYS_CFG1 (0x03) = 0x0A01 -> I_MEAS_EN (bit 9) = 1, CYCLIC_TIMER/DIAG bits
     *   SYS_CFG2 (0x04) = 0x0300 -> timeout & filter config
     *   SYS_DIAG (0x05) = 0x0000 -> normal ISENSE mux, open-load diag off
     *   ADC_CFG  (0x06) = 0x04BF -> PGA auto (4), CC_RST=1, 16-bit ADC1A/1B/2
     *   ADC2_OFFSET_COMP (0x07) = 0x4000 -> FREE_CNT=1 (free-running coulomb cnt)
     */
    tpl->GlobalWriteReg(MC33772_REG_SYS_CFG1, 0x0A01U);
    tpl->GlobalWriteReg(MC33772_REG_SYS_CFG2, 0x0300U);
    tpl->GlobalWriteReg(MC33772_REG_SYS_DIAG, 0x0000U);
    tpl->GlobalWriteReg(MC33772_REG_ADC_CFG,  0x04BFU);
    tpl->WriteReg(1U, MC33772_REG_ADC2_OFFSET_COMP, 0x4000U, false);
    tpl->WriteReg(2U, MC33772_REG_ADC2_OFFSET_COMP, 0x4000U, false);

    /* Step 4: Per-node GPIO_CFG1 (pyro/NTC/analog routing on BMU4 sensor board) */
    tpl->WriteReg(1U, MC33772_REG_GPIO_CFG1, 0x1551U, false);
    tpl->WriteReg(2U, MC33772_REG_GPIO_CFG1, 0x0055U, false);

    /* Step 5: Clear startup fault latches (POR / RESET / COM_ERR) */
    tpl->GlobalWriteReg(MC33772_REG_FAULT1_STATUS, 0x0000U);
    tpl->GlobalWriteReg(MC33772_REG_FAULT2_STATUS, 0x0000U);
    tpl->GlobalWriteReg(MC33772_REG_FAULT3_STATUS, 0x0000U);

    /* Step 6: Verify at least CID 1 responds to a SYS_CFG1 readback */
    uint16_t verifyBuf[4] = {0};
    if (!tpl->ReadRegs(1U, MC33772_REG_SYS_CFG1, 4U, verifyBuf)) {
        return false;
    }

    return true;
}

bool Bmu4Afe::PollNode(uint8_t cid, AfeNodeData &node) {
    uint16_t buf[10];
    bool ok = true;

    /* Block 1: SYS_CFG1..ADC_CFG (0x03 x 4) */
    if (tpl->ReadRegs(cid, MC33772_REG_SYS_CFG1, 4U, buf)) {
        for (int i = 0; i < 4; i++) node.sysCfg[i] = buf[i];
    } else {
        ok = false;
    }

    /* Block 2: GPIO_CFG1 (0x1D x 1) */
    if (tpl->ReadRegs(cid, MC33772_REG_GPIO_CFG1, 1U, buf)) {
        node.gpioCfg1 = buf[0];
    } else {
        ok = false;
    }

    /* Block 3: FAULT1..3 (0x24 x 3) */
    if (tpl->ReadRegs(cid, MC33772_REG_FAULT1_STATUS, 3U, buf)) {
        node.fault[0] = buf[0];
        node.fault[1] = buf[1];
        node.fault[2] = buf[2];
    } else {
        ok = false;
    }

    /* Block 4: CC_NB_SAMPLES..MEAS_ISENSE2 (0x2D x 5) */
    if (tpl->ReadRegs(cid, MC33772_REG_CC_NB_SAMPLES, 5U, buf)) {
        node.ccNbSamples = buf[0];
        node.coulombCnt1 = buf[1];
        node.coulombCnt2 = buf[2];
        node.measIsense1 = buf[3];
        node.measIsense2 = buf[4];

        node.isenseRaw19 = DecodeIsense19(node.measIsense1, node.measIsense2);
        /* PGA_GAIN is in MEAS_ISENSE2 bits [9:8]: 0=4x, 1=16x, 2=64x, 3=256x */
        static const uint16_t gainLut[4] = { 4U, 16U, 64U, 256U };
        node.pgaGain = gainLut[(node.measIsense2 >> 8) & 0x03U];
    } else {
        ok = false;
    }

    /* Block 5: MEAS_CELL cluster (0x3B x 6) */
    if (tpl->ReadRegs(cid, MC33772_REG_MEAS_CELL_START, 6U, buf)) {
        for (int i = 0; i < 6; i++) node.measCell[i] = buf[i];
    } else {
        ok = false;
    }

    /* Block 6: MEAS_AN6..AN0 + IC_TEMP + VBG1A + VBG1B (0x41 x 10)
     * Note MC33772B register map order:
     *   0x41 = AN6, 0x42 = AN5, ..., 0x47 = AN0
     *   0x48 = IC_TEMP, 0x49 = VBG_ADC1A, 0x4A = VBG_ADC1B
     */
    if (tpl->ReadRegs(cid, MC33772_REG_MEAS_AN_START, 10U, buf)) {
        for (int i = 0; i < 7; i++) {
            uint8_t anIdx = static_cast<uint8_t>(6 - i);
            node.measAn[anIdx] = buf[i];
            /* Lower 15 bits hold unsigned ADC measurement (bit 15 = DATA_RDY) */
            node.anPinMv[anIdx] = static_cast<float>(buf[i] & 0x7FFFU) * MC33772_AN_MV_PER_LSB;
        }
        node.measIcTemp = buf[7];
        node.measVbg1A  = buf[8];
        node.measVbg1B  = buf[9];
        node.icTempDegC = (static_cast<float>(node.measIcTemp & 0x7FFFU) * MC33772_TEMP_C_PER_LSB) - 273.15f;
    } else {
        ok = false;
    }

    node.valid = ok;
    return ok;
}

float Bmu4Afe::GetAnPinMvByIndex(int idx) const {
    if (idx >= 0 && idx <= 6) {
        return cid1.anPinMv[idx];
    }
    if (idx >= 7 && idx <= 13) {
        return cid2.anPinMv[idx - 7];
    }
    return 0.0f;
}

void Bmu4Afe::ComputeMeasurements() {
    /* 1. Shunt current in mA from signed 19-bit ISENSE (0.6 uV/LSB)
     *    I [A]  = V_shunt [uV] / R_shunt [uOhm]
     *    I [mA] = (V_shunt [uV] * 1000.0) / R_shunt [uOhm]
     */
    float rawSel = 0.0f;
    int currSrc = Param::GetInt(Param::CurrSource);
    if (currSrc == 1 && cid2.valid) {
        rawSel = static_cast<float>(cid2.isenseRaw19);
    } else if (currSrc == 2 && cid1.valid && cid2.valid) {
        rawSel = 0.5f * static_cast<float>(cid1.isenseRaw19 + cid2.isenseRaw19);
    } else if (cid1.valid) {
        rawSel = static_cast<float>(cid1.isenseRaw19);
    } else if (cid2.valid) {
        rawSel = static_cast<float>(cid2.isenseRaw19);
    }

    float shuntUv = rawSel * MC33772_ISENSE_UV_PER_LSB;
    float shuntUohm = Param::GetFloat(Param::ShuntR_uOhm);
    if (shuntUohm < 1.0f) {
        shuntUohm = 49.0f;
    }
    float sign = (Param::GetInt(Param::CurrSign) < 0) ? -1.0f : 1.0f;
    float offsetMa = Param::GetFloat(Param::CurrOffset_mA);

    float iMa = (sign * (shuntUv * 1000.0f) / shuntUohm) + offsetMa;
    currentMa = static_cast<int32_t>(iMa);

    Param::SetFloat(Param::shunt_uV, shuntUv);
    Param::SetInt(Param::idc_mA, currentMa);
    Param::SetFloat(Param::idc, iMa * 0.001f);

    /* 2. Pack, Link, and DC-Inlet voltages from configurable MEAS_ANx channels
     *    V_hv [V] = (V_pin [mV] * 0.001) * Scale [V/V] + Offset [V]
     */
    float packV = (GetAnPinMvByIndex(Param::GetInt(Param::PackV_Chan)) * 0.001f) *
                  Param::GetFloat(Param::PackV_Scale) +
                  Param::GetFloat(Param::PackV_Offset);
    float linkV = (GetAnPinMvByIndex(Param::GetInt(Param::LinkV_Chan)) * 0.001f) *
                  Param::GetFloat(Param::LinkV_Scale) +
                  Param::GetFloat(Param::LinkV_Offset);
    float dcinV = (GetAnPinMvByIndex(Param::GetInt(Param::DcInV_Chan)) * 0.001f) *
                  Param::GetFloat(Param::DcInV_Scale) +
                  Param::GetFloat(Param::DcInV_Offset);

    packVoltMv = static_cast<int32_t>(packV * 1000.0f);
    linkVoltMv = static_cast<int32_t>(linkV * 1000.0f);
    dcInVoltMv = static_cast<int32_t>(dcinV * 1000.0f);

    Param::SetFloat(Param::udc_pack, packV);
    Param::SetFloat(Param::udc_link, linkV);
    Param::SetFloat(Param::udc_dcin, dcinV);
}

void Bmu4Afe::PublishParams() {
    Param::SetInt(Param::tpl_state, static_cast<int32_t>(state));
    if (tpl != nullptr) {
        Param::SetInt(Param::tpl_ok_cnt, static_cast<int32_t>(tpl->GetOkCount()));
        Param::SetInt(Param::tpl_err_cnt, static_cast<int32_t>(tpl->GetErrCount()));
        Param::SetInt(Param::tpl_crc_err, static_cast<int32_t>(tpl->GetCrcErrors()));
    }

    Param::SetInt(Param::isense_raw1, cid1.isenseRaw19);
    Param::SetInt(Param::isense_raw2, cid2.isenseRaw19);
    Param::SetInt(Param::pga_gain1, static_cast<int32_t>(cid1.pgaGain));
    Param::SetFloat(Param::ic_temp1, cid1.icTempDegC);
    Param::SetFloat(Param::ic_temp2, cid2.icTempDegC);

    Param::SetFloat(Param::cid1_an0, cid1.anPinMv[0]);
    Param::SetFloat(Param::cid1_an1, cid1.anPinMv[1]);
    Param::SetFloat(Param::cid1_an2, cid1.anPinMv[2]);
    Param::SetFloat(Param::cid1_an3, cid1.anPinMv[3]);
    Param::SetFloat(Param::cid1_an4, cid1.anPinMv[4]);
    Param::SetFloat(Param::cid1_an5, cid1.anPinMv[5]);
    Param::SetFloat(Param::cid1_an6, cid1.anPinMv[6]);

    Param::SetFloat(Param::cid2_an0, cid2.anPinMv[0]);
    Param::SetFloat(Param::cid2_an1, cid2.anPinMv[1]);
    Param::SetFloat(Param::cid2_an2, cid2.anPinMv[2]);
    Param::SetFloat(Param::cid2_an3, cid2.anPinMv[3]);
    Param::SetFloat(Param::cid2_an4, cid2.anPinMv[4]);
    Param::SetFloat(Param::cid2_an5, cid2.anPinMv[5]);
    Param::SetFloat(Param::cid2_an6, cid2.anPinMv[6]);

    Param::SetInt(Param::cid1_fault1, cid1.fault[0]);
    Param::SetInt(Param::cid1_fault2, cid1.fault[1]);
    Param::SetInt(Param::cid1_fault3, cid1.fault[2]);
    Param::SetInt(Param::cid2_fault1, cid2.fault[0]);
    Param::SetInt(Param::cid2_fault2, cid2.fault[1]);
    Param::SetInt(Param::cid2_fault3, cid2.fault[2]);
}

void Bmu4Afe::Task10Ms() {
    if (tpl == nullptr) {
        return;
    }

    switch (state) {
    case AfeState::OFF:
        break;

    case AfeState::WAKE:
        tpl->WakeUp();
        state = AfeState::INIT;
        break;

    case AfeState::INIT:
        if (InitChain()) {
            msSinceGoodPoll = 0;
            state = AfeState::RUN;
        } else {
            ErrorMessage::Post(ERR_TPLINIT);
            retryTimerMs = 500U;
            state = AfeState::FAULT;
        }
        break;

    case AfeState::RUN: {
        /* 1. Trigger a fresh 16-bit ADC conversion on both AFEs:
         *    ADC_CFG = 0x?C3F (high nibble = rolling TAG_ID 0..15, SOC = 1).
         */
        uint16_t adcCfgVal = static_cast<uint16_t>((static_cast<uint16_t>(adcTagId & 0x0FU) << 12) | 0x0C3FU);
        adcTagId = static_cast<uint8_t>((adcTagId + 1U) & 0x0FU);
        tpl->GlobalWriteReg(MC33772_REG_ADC_CFG, adcCfgVal);

        /* Wait for 16-bit ADC end-of-conversion (typ 520 us, max 546 us) */
        delay_us(600);

        /* 2. Poll CID 1 and CID 2 */
        bool ok1 = PollNode(1U, cid1);
        bool ok2 = PollNode(2U, cid2);

        if (ok1 || ok2) {
            msSinceGoodPoll = 0;
            ComputeMeasurements();
        } else {
            if (msSinceGoodPoll < 60000U) {
                msSinceGoodPoll += 10U;
            }
            uint32_t limitMs = static_cast<uint32_t>(Param::GetInt(Param::TplTimeoutMs));
            if (msSinceGoodPoll > limitMs) {
                ErrorMessage::Post(ERR_TPLLOST);
                retryTimerMs = 500U;
                state = AfeState::FAULT;
            }
        }
        break;
    }

    case AfeState::FAULT:
        if (msSinceGoodPoll < 60000U) {
            msSinceGoodPoll += 10U;
        }
        if (retryTimerMs > 10U) {
            retryTimerMs -= 10U;
        } else {
            /* Automatically re-wake and re-init the TPL chain */
            state = AfeState::WAKE;
        }
        break;
    }

    PublishParams();
}
