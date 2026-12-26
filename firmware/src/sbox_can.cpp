/*
 * BMU4 Open-SBox — ZombieVerter BMW PHEV SBox CAN Protocol Drop-In
 */
#include "sbox_can.h"
#include "errormessage.h"
#include "params.h"

/* BMW / Maxim CRC-8 lookup table (poly 0x31 reflected = 0x8C).
 * Exact copy of crc_array[] in ZombieVerter src/bmw_sbox.cpp.
 */
static const uint8_t s_bmwCrcTable[256] = {
    0x00, 0x5e, 0xbc, 0xe2, 0x61, 0x3f, 0xdd, 0x83, 0xc2, 0x9c, 0x7e, 0x20,
    0xa3, 0xfd, 0x1f, 0x41, 0x9d, 0xc3, 0x21, 0x7f, 0xfc, 0xa2, 0x40, 0x1e,
    0x5f, 0x01, 0xe3, 0xbd, 0x3e, 0x60, 0x82, 0xdc, 0x23, 0x7d, 0x9f, 0xc1,
    0x42, 0x1c, 0xfe, 0xa0, 0xe1, 0xbf, 0x5d, 0x03, 0x80, 0xde, 0x3c, 0x62,
    0xbe, 0xe0, 0x02, 0x5c, 0xdf, 0x81, 0x63, 0x3d, 0x7c, 0x22, 0xc0, 0x9e,
    0x1d, 0x43, 0xa1, 0xff, 0x46, 0x18, 0xfa, 0xa4, 0x27, 0x79, 0x9b, 0xc5,
    0x84, 0xda, 0x38, 0x66, 0xe5, 0xbb, 0x59, 0x07, 0xdb, 0x85, 0x67, 0x39,
    0xba, 0xe4, 0x06, 0x58, 0x19, 0x47, 0xa5, 0xfb, 0x78, 0x26, 0xc4, 0x9a,
    0x65, 0x3b, 0xd9, 0x87, 0x04, 0x5a, 0xb8, 0xe6, 0xa7, 0xf9, 0x1b, 0x45,
    0xc6, 0x98, 0x7a, 0x24, 0xf8, 0xa6, 0x44, 0x1a, 0x99, 0xc7, 0x25, 0x7b,
    0x3a, 0x64, 0x86, 0xd8, 0x5b, 0x05, 0xe7, 0xb9, 0x8c, 0xd2, 0x30, 0x6e,
    0xed, 0xb3, 0x51, 0x0f, 0x4e, 0x10, 0xf2, 0xac, 0x2f, 0x71, 0x93, 0xcd,
    0x11, 0x4f, 0xad, 0xf3, 0x70, 0x2e, 0xcc, 0x92, 0xd3, 0x8d, 0x6f, 0x31,
    0xb2, 0xec, 0x0e, 0x50, 0xaf, 0xf1, 0x13, 0x4d, 0xce, 0x90, 0x72, 0x2c,
    0x6d, 0x33, 0xd1, 0x8f, 0x0c, 0x52, 0xb0, 0xee, 0x32, 0x6c, 0x8e, 0xd0,
    0x53, 0x0d, 0xef, 0xb1, 0xf0, 0xae, 0x4c, 0x12, 0x91, 0xcf, 0x2d, 0x73,
    0xca, 0x94, 0x76, 0x28, 0xab, 0xf5, 0x17, 0x49, 0x08, 0x56, 0xb4, 0xea,
    0x69, 0x37, 0xd5, 0x8b, 0x57, 0x09, 0xeb, 0xb5, 0x36, 0x68, 0x8a, 0xd4,
    0x95, 0xcb, 0x29, 0x77, 0xf4, 0xaa, 0x48, 0x16, 0xe9, 0xb7, 0x55, 0x0b,
    0x88, 0xd6, 0x34, 0x6a, 0x2b, 0x75, 0x97, 0xc9, 0x4a, 0x14, 0xf6, 0xa8,
    0x74, 0x2a, 0xc8, 0x96, 0x15, 0x4b, 0xa9, 0xf7, 0xb6, 0xe8, 0x0a, 0x54,
    0xd7, 0x89, 0x6b, 0x35
};

uint8_t SboxCan::BmwCrc8(const uint8_t *data, uint16_t len) {
    uint8_t crc = 0;
    for (uint16_t i = 0; i < len; i++) {
        crc = s_bmwCrcTable[data[i] ^ crc];
    }
    return crc;
}

void SboxCan::Init(CanHardware *canHw) {
    can = canHw;
    lastCmdByte = SBOX_CMD_ALL_OFF;
    lastByte2   = 0xFFU;
    enable300Ok = false;
    msSince100  = 10000U;
    msSince300  = 10000U;
    txAccumMs   = 0;

    if (can != nullptr) {
        can->AddCallback(this);
        HandleClear();
    }
}

void SboxCan::HandleClear() {
    if (can != nullptr) {
        can->RegisterUserMessage(SBOX_CAN_ID_CMD_100);
        can->RegisterUserMessage(SBOX_CAN_ID_EN_300);
    }
}

void SboxCan::HandleRx(uint32_t canId, uint32_t data[2], uint8_t dlc) {
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(data);

    if (canId == SBOX_CAN_ID_EN_300 && dlc >= 2U) {
        /* ZombieVerter sends [0xFF, 0xFE, 0xFF, 0xFF] on 0x300 */
        enable300Ok = (bytes[1] == 0xFEU);
        msSince300  = 0;
        Param::SetInt(Param::sbox_en300, enable300Ok ? 1 : 0);
    } else if (canId == SBOX_CAN_ID_CMD_100 && dlc >= 4U) {
        if (Param::GetInt(Param::CheckCrc100) != 0) {
            /* Match ZombieVerter bmw_sbox.cpp: CRC is calculated over 8 bytes
             * with bytes[3..7] zeroed before storing the CRC into byte 3.
             */
            uint8_t crcBuf[8] = { bytes[0], bytes[1], bytes[2], 0, 0, 0, 0, 0 };
            uint8_t expected = BmwCrc8(crcBuf, 8U);
            if (bytes[3] != expected) {
                ErrorMessage::Post(ERR_CRC100ERR);
                return;
            }
        }
        lastCmdByte = bytes[0];
        lastByte2   = bytes[2];
        msSince100  = 0;
        Param::SetInt(Param::sbox_cmd, lastCmdByte);
    }
}

bool SboxCan::IsCcsRequested() const {
    return (lastCmdByte == SBOX_CMD_CCS_CHARGE) ||
           (lastCmdByte == SBOX_CMD_RUN_CHARGE && lastByte2 == SBOX_B2_CCS_ENABLE);
}

bool SboxCan::IsCanFresh() const {
    uint32_t timeoutMs = static_cast<uint32_t>(Param::GetInt(Param::CanTimeoutMs));
    if (timeoutMs == 0U) {
        return true; /* Timeout disabled by user parameter */
    }
    return msSince100 <= timeoutMs;
}

void SboxCan::SendSigned24(uint32_t canId, int32_t value) {
    if (can == nullptr) {
        return;
    }
    /* Clamp to signed 24-bit range [-8388608, +8388607] */
    if (value > 8388607) {
        value = 8388607;
    } else if (value < -8388608) {
        value = -8388608;
    }

    uint32_t raw = static_cast<uint32_t>(value) & 0x00FFFFFFUL;
    uint32_t data[2] = { 0, 0 };
    uint8_t *bytes = reinterpret_cast<uint8_t *>(data);
    bytes[0] = static_cast<uint8_t>(raw & 0xFFU);
    bytes[1] = static_cast<uint8_t>((raw >> 8) & 0xFFU);
    bytes[2] = static_cast<uint8_t>((raw >> 16) & 0xFFU);
    bytes[3] = 0x00U;

    can->Send(canId, data, 4U);
}

void SboxCan::Task10Ms(int32_t currentMa, int32_t packVoltMv, int32_t linkVoltMv) {
    if (msSince100 < 60000U) {
        msSince100 += 10U;
    }
    if (msSince300 < 60000U) {
        msSince300 += 10U;
    }

    /* Expire 0x300 enable if 0x300 stops arriving */
    uint32_t timeoutMs = static_cast<uint32_t>(Param::GetInt(Param::CanTimeoutMs));
    if (timeoutMs > 0U && msSince300 > timeoutMs) {
        enable300Ok = false;
        Param::SetInt(Param::sbox_en300, 0);
    }

    /* Transmit 0x200 (current mA), 0x210 (pack mV), 0x220 (output/link mV) */
    uint16_t txPeriod = static_cast<uint16_t>(Param::GetInt(Param::SboxTxPeriod));
    if (txPeriod < 10U) {
        txPeriod = 10U;
    }
    txAccumMs += 10U;
    if (txAccumMs >= txPeriod) {
        txAccumMs = 0;

        /* ZombieVerter bmw_sbox.cpp ignores 0x210/0x220 >= 600000 mV */
        if (packVoltMv < 0) packVoltMv = 0;
        if (packVoltMv > 599999) packVoltMv = 599999;
        if (linkVoltMv < 0) linkVoltMv = 0;
        if (linkVoltMv > 599999) linkVoltMv = 599999;

        SendSigned24(SBOX_CAN_ID_CURR_200, currentMa);
        SendSigned24(SBOX_CAN_ID_VBAT_210, packVoltMv);
        SendSigned24(SBOX_CAN_ID_VOUT_220, linkVoltMv);
    }
}
