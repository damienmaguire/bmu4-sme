/*
 * BMU4 Open-SBox — Contactor Execution & Local Safety Failsafes
 *
 * Plain-English overview:
 *   ZombieVerter owns the high-level precharge/run state machine and sends
 *   direct contactor commands via CAN 0x100 / 0x300. This module executes
 *   those commands on the NCV8402ADDR2G low-side drivers while enforcing
 *   three local hardware/comms failsafes:
 *     1. CAN command timeout (CanTimeoutMs) -> open all contactors.
 *     2. HVIL interlock open (when HvilEnable == 1) -> open all contactors.
 *     3. TPL comms loss (when TplFailsafe == 1) -> open all contactors.
 *
 *   During a Precharge (0xA6) -> Run (0xAA) transition, Precharge is held
 *   closed for PrechOverlap ms (default 50 ms) after Main Positive closes
 *   so the DC link never dips during handover (make-before-break).
 */
#ifndef CONTACTOR_CTRL_H_INCLUDED
#define CONTACTOR_CTRL_H_INCLUDED

#include <stdint.h>

/* Bitmask published in Param::failsafe_flg */
#define FAILSAFE_CAN_TIMEOUT   (1U << 0)
#define FAILSAFE_NO_300_EN     (1U << 1)
#define FAILSAFE_HVIL_OPEN     (1U << 2)
#define FAILSAFE_TPL_LOST      (1U << 3)

/* Bitmask published in Param::cont_state */
#define CONT_BIT_MAIN_NEG      (1U << 0)
#define CONT_BIT_PRECHARGE     (1U << 1)
#define CONT_BIT_MAIN_POS      (1U << 2)
#define CONT_BIT_REED_LS       (1U << 3)
#define CONT_BIT_CCS_POS       (1U << 4)
#define CONT_BIT_CCS_NEG       (1U << 5)

class ContactorCtrl {
public:
    /* Force all contactor outputs OFF immediately at boot */
    void Init();

    /* Call every 10 ms with latest SBox CAN command and TPL health */
    void Task10Ms(uint8_t sboxCmdByte, bool ccsRequested, bool canFresh, bool enable300Ok, bool tplOk);

    /* Immediately de-energise all contactor coils */
    void OpenAll();

    uint8_t GetContactorBits() const { return outBits; }
    uint8_t GetFailsafeFlags() const { return failsafeFlags; }

private:
    void ApplyOutputs(bool mainNeg, bool precharge, bool mainPos, bool reedLs, bool ccsPos, bool ccsNeg);

    uint8_t  outBits = 0;
    uint8_t  failsafeFlags = 0;
    uint16_t prechOverlapTimerMs = 0;
    bool     wasPrecharging = false;
};

#endif /* CONTACTOR_CTRL_H_INCLUDED */
