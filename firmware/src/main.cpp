/*
 * BMU4 Open-SBox — Main Entry Point (BMU_Logic_V1, STM32F103RBT6)
 *
 * Runs as an open-source drop-in ZombieVerter BMW PHEV SBox replacement on
 * top of the BMW BMU4 / SME bottom sensor board (MC33664 + dual MC33772B).
 */
#include "bmu4_afe.h"
#include "canmap.h"
#include "cansdo.h"
#include "contactor_ctrl.h"
#include "digio.h"
#include "errormessage.h"
#include "hwdefs.h"
#include "hwinit.h"
#include "param_save.h"
#include "params.h"
#include "sbox_can.h"
#include "stm32_can.h"
#include "stm32scheduler.h"
#include "terminal.h"
#include "terminalcommands.h"
#include "tpl_mc33664.h"
#include <libopencm3/stm32/can.h>
#include <libopencm3/stm32/iwdg.h>
#include <libopencm3/stm32/usart.h>
#include <libopencm3/stm32/rtc.h>
#include <libopencm3/stm32/timer.h>

extern const TERM_CMD TermCmds[];

static Stm32Scheduler *scheduler = nullptr;
static Stm32Can       *can1      = nullptr;
static CanMap         *canMap    = nullptr;
static CanSdo         *canSdo    = nullptr;
static Terminal       *terminal  = nullptr;

static TplMc33664     tpl;
static Bmu4Afe        afe;
static SboxCan        sboxCan;
static ContactorCtrl  contactors;

/* 10 ms real-time task:
 *   1. Poll dual MC33772B AFEs over MC33664 TPL (current, voltages, temps, faults).
 *   2. Transmit ZombieVerter SBox CAN frames (0x200, 0x210, 0x220) and check RX timeouts.
 *   3. Execute direct contactor commands with local HVIL / CAN / TPL failsafes.
 */
static void Ms10Task(void) {
    afe.Task10Ms();
    sboxCan.Task10Ms(afe.GetCurrentMa(), afe.GetPackVoltMv(), afe.GetLinkVoltMv());
    contactors.Task10Ms(sboxCan.GetCmdByte(),
                        sboxCan.IsCcsRequested(),
                        sboxCan.IsCanFresh(),
                        sboxCan.IsEnable300Ok(),
                        afe.IsCommsOk());
}

/* 100 ms housekeeping task:
 *   - Blink PC13 activity LED (fast blink when TPL running, slow blink otherwise)
 *   - Update libopeninv CAN map TX & error timestamps
 *   - Feed independent watchdog
 */
static void Ms100Task(void) {
    static uint8_t ledDiv = 0;
    ledDiv++;

    if (afe.IsCommsOk()) {
        /* 2.5 Hz blink when TPL is healthy */
        if ((ledDiv & 0x01U) == 0U) {
            DigIo::led_out.Toggle();
        }
    } else {
        /* 1 Hz blink while waiting for TPL link */
        if ((ledDiv % 5U) == 0U) {
            DigIo::led_out.Toggle();
        }
    }

    ErrorMessage::SetTime(rtc_get_counter_val());
    if (canMap != nullptr) {
        canMap->SendAll();
    }
    iwdg_reset();
}

/* Called by libopeninv whenever a parameter is modified over console or CAN SDO */
void Param::Change(Param::PARAM_NUM paramNum) {
    if (paramNum == Param::CanSpeed && can1 != nullptr) {
        can1->SetBaudrate(static_cast<CanHardware::baudrates>(Param::GetInt(Param::CanSpeed)));
    }
}

/* libopeninv scheduler timer ISR */
extern "C" void tim4_isr(void) {
    if (scheduler != nullptr) {
        scheduler->Run();
    }
}


int main(void) {
    clock_setup();
    afio_setup();
    rtc_setup();
    dwt_delay_init();

    /* Configure all DigIo pins and immediately force all contactors OFF */
    DIG_IO_CONFIGURE(DIG_IO_LIST);
    contactors.Init();

    /* Load saved parameters from top flash page (or defaults if blank/corrupt) */
    if (parm_load() != 0) {
        Param::LoadDefaults();
    }

    /* Bring up CAN1 (PA11/PA12, 500 kbps default), libopeninv CanMap/SDO, and SBox CAN */
    Stm32Can c1(CAN1, static_cast<CanHardware::baudrates>(Param::GetInt(Param::CanSpeed)), false);
    CanMap cm(&c1);
    CanSdo sdo(&c1, &cm);
    can1   = &c1;
    canMap = &cm;
    canSdo = &sdo;

    sboxCan.Init(can1);
    TerminalCommands::SetCanMap(canMap);

    /* Bring up USART3 terminal (PB10/PB11, 115200 baud, DMA1 Ch2/Ch3) */
    Terminal term(TERM_USART, TermCmds);
    terminal = &term;

    /* Bring up MC33664 TPL bridge (SPI1 TX + SPI2 DMA1 Ch4 RX) & dual MC33772B AFE */
    tpl.Init();
    afe.Init(&tpl);

    /* Configure TIM4 scheduler (10 ms real-time + 100 ms housekeeping) */
    Stm32Scheduler sched(TIM4);
    scheduler = &sched;
    scheduler->AddTask(Ms10Task, 10);
    scheduler->AddTask(Ms100Task, 100);

    nvic_setup();

    /* Independent watchdog (~1 s timeout) so a hang always resets & opens contactors */
    iwdg_set_period_ms(1000);
    iwdg_start();

    /* Main loop: service USART3 console / WiFi web interface */
    while (true) {
        terminal->Run();
    }
    return 0;
}
