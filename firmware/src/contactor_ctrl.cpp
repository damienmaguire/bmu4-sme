/*
 * BMU4 Open-SBox — Contactor Execution & Local Safety Failsafes
 */
#include "contactor_ctrl.h"
#include "digio.h"
#include "errormessage.h"
#include "params.h"
#include "sbox_can.h"

void ContactorCtrl::Init() {
    prechOverlapTimerMs = 0;
    wasPrecharging = false;
    failsafeFlags = 0;
    OpenAll();
}

void ContactorCtrl::OpenAll() {
    ApplyOutputs(false, false, false, false, false, false);
    prechOverlapTimerMs = 0;
    wasPrecharging = false;
}

void ContactorCtrl::ApplyOutputs(bool mainNeg, bool precharge, bool mainPos,
                                 bool reedLs, bool ccsPos, bool ccsNeg) {
    /* NCV8402ADDR2G inputs are active-high (high = low-side FET ON = coil energised) */
    if (mainNeg)   DigIo::cont_main_neg.Set();   else DigIo::cont_main_neg.Clear();
    if (precharge) DigIo::cont_precharge.Set();  else DigIo::cont_precharge.Clear();
    if (mainPos)   DigIo::cont_main_pos.Set();   else DigIo::cont_main_pos.Clear();
    if (reedLs)    DigIo::cont_reed_ls.Set();    else DigIo::cont_reed_ls.Clear();
    if (ccsPos)    DigIo::cont_ccs_pos.Set();    else DigIo::cont_ccs_pos.Clear();
    if (ccsNeg)    DigIo::cont_ccs_neg.Set();    else DigIo::cont_ccs_neg.Clear();

    outBits = static_cast<uint8_t>(
        (mainNeg   ? CONT_BIT_MAIN_NEG  : 0U) |
        (precharge ? CONT_BIT_PRECHARGE : 0U) |
        (mainPos   ? CONT_BIT_MAIN_POS  : 0U) |
        (reedLs    ? CONT_BIT_REED_LS   : 0U) |
        (ccsPos    ? CONT_BIT_CCS_POS   : 0U) |
        (ccsNeg    ? CONT_BIT_CCS_NEG   : 0U)
    );
    Param::SetInt(Param::cont_state, outBits);
}

void ContactorCtrl::Task10Ms(uint8_t sboxCmdByte, bool ccsRequested,
                             bool canFresh, bool enable300Ok, bool tplOk) {
    /* 1. Read physical HVIL and KL15 inputs (stubbed pins until Bob's schematic lands) */
    bool rawHvil = DigIo::hvil_in.Get();
    bool hvilClosed = (Param::GetInt(Param::HvilActiveHi) != 0) ? rawHvil : !rawHvil;
    bool kl15On = DigIo::kl15_in.Get();

    Param::SetInt(Param::hvil_ok, hvilClosed ? 1 : 0);
    Param::SetInt(Param::kl15_on, kl15On ? 1 : 0);

    /* 2. Evaluate local safety failsafes */
    uint8_t flags = 0;

    if (!canFresh) {
        flags |= FAILSAFE_CAN_TIMEOUT;
        if (outBits != 0U) {
            ErrorMessage::Post(ERR_CANTIMEOUT);
        }
    }

    if (Param::GetInt(Param::Require300) != 0 && !enable300Ok) {
        flags |= FAILSAFE_NO_300_EN;
    }

    if (Param::GetInt(Param::HvilEnable) != 0 && !hvilClosed) {
        flags |= FAILSAFE_HVIL_OPEN;
        if (outBits != 0U) {
            ErrorMessage::Post(ERR_HVILOPEN);
        }
    }

    if (Param::GetInt(Param::TplFailsafe) != 0 && !tplOk) {
        flags |= FAILSAFE_TPL_LOST;
    }

    failsafeFlags = flags;
    Param::SetInt(Param::failsafe_flg, failsafeFlags);

    /* 3. If ANY failsafe is active, immediately open all contactors */
    if (failsafeFlags != 0U) {
        OpenAll();
        return;
    }

    /* 4. Execute direct contactor command from ZombieVerter 0x100 CCByte:
     *      0x00 = All OFF
     *      0xA6 = Main Negative + Precharge ON
     *      0xAA = Main Negative + Main Positive ON (with optional make-before-break
     *             precharge overlap for PrechOverlap ms)
     */
    bool reqNeg   = false;
    bool reqPrech = false;
    bool reqPos   = false;

    if (sboxCmdByte == SBOX_CMD_PRECHARGE) {
        reqNeg   = true;
        reqPrech = true;
        reqPos   = false;
        wasPrecharging = true;
        prechOverlapTimerMs = static_cast<uint16_t>(Param::GetInt(Param::PrechOverlap));
    } else if (sboxCmdByte == SBOX_CMD_RUN_CHARGE || sboxCmdByte == SBOX_CMD_CCS_CHARGE) {
        reqNeg = true;
        reqPos = true;
        if (wasPrecharging && prechOverlapTimerMs > 0U) {
            /* Hold precharge closed briefly while Main Pos closes */
            reqPrech = true;
            if (prechOverlapTimerMs > 10U) {
                prechOverlapTimerMs -= 10U;
            } else {
                prechOverlapTimerMs = 0U;
                wasPrecharging = false;
            }
        } else {
            reqPrech = false;
            wasPrecharging = false;
        }
    } else {
        /* 0x00 or any unrecognised CCByte -> safe all-OFF */
        reqNeg = false;
        reqPrech = false;
        reqPos = false;
        wasPrecharging = false;
        prechOverlapTimerMs = 0U;
    }

    /* Safety interlock for CCS fast-charge contactors (CCS+ and CCS-):
     *   - Only permitted after precharge is complete (MainNeg && MainPos && !Precharge)
     *   - Automatically dropped on any failsafe (CAN timeout, HVIL open, 0x300 loss, TPL loss)
     *   - Controlled by CcsMode:
     *       0 = Disabled (always OFF, safe default)
     *       1 = CAN 0x100 CCS command (CCByte == 0xEA or byte[2] == 0xAA with CCByte == 0xAA)
     *       2 = Follow Run/Charge (bench test only)
     */
    int ccsMode = Param::GetInt(Param::CcsMode);
    bool mainReadyForCcs = reqNeg && reqPos && !reqPrech;
    bool reqCcs = false;
    if (mainReadyForCcs) {
        if (ccsMode == 1 && ccsRequested) {
            reqCcs = true;
        } else if (ccsMode == 2) {
            reqCcs = true;
        }
    }

    bool reqReed = (Param::GetInt(Param::ReedEnable) != 0) && (reqNeg || reqPos);
    ApplyOutputs(reqNeg, reqPrech, reqPos, reqReed, reqCcs, reqCcs);
}
