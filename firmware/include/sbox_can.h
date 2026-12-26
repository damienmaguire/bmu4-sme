/*
 * BMU4 Open-SBox — ZombieVerter BMW PHEV SBox CAN Protocol Drop-In
 *
 * Verified byte-for-byte against ZombieVerter (Stm32-vcu) src/bmw_sbox.cpp
 * and src/utils.cpp (ShuntType == 2, BMW SBox):
 *
 *   RX from ZombieVerter (sent every 10 ms by SBOX::ControlContactors):
 *     0x300 (DLC 4): [0xFF, 0xFE, 0xFF, 0xFF]
 *       byte 1 == 0xFE enables contactor closing.
 *     0x100 (DLC 4): [CCByte, (ctr << 4) | 0x01, 0xFF, CRC8]
 *       byte 0 (CCByte):
 *         0x00 = All contactors OFF (MOD_OFF / precharge fail)
 *         0xA6 = Precharge + Main Negative ON (MOD_PRECHARGE)
 *         0xAA = Main Positive + Main Negative ON (MOD_RUN / MOD_CHARGE)
 *       byte 1: upper nibble rolling counter (0..0xE), lower nibble 0x1
 *       byte 2: 0xFF
 *       byte 3: Maxim/Dallas CRC-8 (poly 0x31 reflected, init 0x00) computed
 *               over 8 bytes: [b0, b1, b2, 0x00, 0x00, 0x00, 0x00, 0x00].
 *
 *   TX to ZombieVerter (read by SBOX::DecodeCAN -> handle200/210/220):
 *     0x200 (DLC 4): Current in mA, signed 24-bit little-endian in bytes [0..2]
 *     0x210 (DLC 4): Pack / Battery Voltage in mV, signed 24-bit LE in bytes [0..2]
 *     0x220 (DLC 4): Output / Link Voltage in mV, signed 24-bit LE in bytes [0..2]
 *     (ZombieVerter ignores 0x210/0x220 readings >= 600000 mV as implausible.)
 */
#ifndef SBOX_CAN_H_INCLUDED
#define SBOX_CAN_H_INCLUDED

#include <stdint.h>
#include "canhardware.h"

/* SBox CAN IDs */
#define SBOX_CAN_ID_CMD_100   0x100U
#define SBOX_CAN_ID_EN_300    0x300U
#define SBOX_CAN_ID_CURR_200  0x200U
#define SBOX_CAN_ID_VBAT_210  0x210U
#define SBOX_CAN_ID_VOUT_220  0x220U

/* SBox 0x100 CCByte command values from ZombieVerter bmw_sbox.cpp */
#define SBOX_CMD_ALL_OFF      0x00U
#define SBOX_CMD_PRECHARGE    0xA6U
#define SBOX_CMD_RUN_CHARGE   0xAAU
/* Extension for CCS fast-charge contactors (unmodified ZombieVerter bmw_sbox.cpp
 * only sends 0x00/0xA6/0xAA with byte[2]=0xFF; when CCS CAN support is added,
 * send CCByte=0xEA or byte[2]=0xAA alongside CCByte=0xAA). */
#define SBOX_CMD_CCS_CHARGE   0xEAU
#define SBOX_B2_CCS_ENABLE    0xAAU

class SboxCan : public CanCallback {
public:
    void Init(CanHardware *canHw);

    /* CanCallback override: called by Stm32Can when 0x100 or 0x300 arrives */
    void HandleRx(uint32_t canId, uint32_t data[2], uint8_t dlc) override;
    void HandleClear() override;

    /* Call every 10 ms to update RX timeouts and transmit 0x200/0x210/0x220 */
    void Task10Ms(int32_t currentMa, int32_t packVoltMv, int32_t linkVoltMv);

    /* Latest validated command state for ContactorCtrl */
    uint8_t  GetCmdByte() const      { return lastCmdByte; }
    bool     IsCcsRequested() const;
    bool     IsEnable300Ok() const   { return enable300Ok; }
    bool     IsCanFresh() const;
    uint32_t GetMsSinceCmd100() const { return msSince100; }

    /* BMW / Maxim CRC-8 (poly 0x31 reflected, exact match to bmw_sbox.cpp) */
    static uint8_t BmwCrc8(const uint8_t *data, uint16_t len);

private:
    void SendSigned24(uint32_t canId, int32_t value);

    CanHardware *can = nullptr;
    uint8_t  lastCmdByte = SBOX_CMD_ALL_OFF;
    uint8_t  lastByte2   = 0xFFU;
    bool     enable300Ok = false;
    uint32_t msSince100  = 10000U;
    uint32_t msSince300  = 10000U;
    uint16_t txAccumMs   = 0;
};

#endif /* SBOX_CAN_H_INCLUDED */
