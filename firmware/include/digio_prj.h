/*
 * BMU4 Open-SBox — Digital I/O list for libopeninv DigIo
 *
 * Pin assignments are centralised in board_pins.h.
 * Active-low / active-high polarity is handled in the drivers.
 */
#ifndef DIGIO_PRJ_H_INCLUDED
#define DIGIO_PRJ_H_INCLUDED

#include "board_pins.h"

#define DIG_IO_LIST                                                              \
    DIG_IO_ENTRY(led_out,        ACT_LED_PORT,        ACT_LED_PIN,        PinMode::OUTPUT)   \
    DIG_IO_ENTRY(tpl_en,         TPL_EN_PORT,         TPL_EN_PIN,         PinMode::OUTPUT)   \
    DIG_IO_ENTRY(tpl_csb_tx,     TPL_TX_PORT,         TPL_TX_CSB_PIN,     PinMode::OUTPUT)   \
    DIG_IO_ENTRY(tpl_intb,       TPL_INTB_PORT,       TPL_INTB_PIN,       PinMode::INPUT_PU) \
    DIG_IO_ENTRY(cont_main_pos,  CONT_MAIN_POS_PORT,  CONT_MAIN_POS_PIN,  PinMode::OUTPUT)   \
    DIG_IO_ENTRY(cont_main_neg,  CONT_MAIN_NEG_PORT,  CONT_MAIN_NEG_PIN,  PinMode::OUTPUT)   \
    DIG_IO_ENTRY(cont_precharge, CONT_PRECHARGE_PORT, CONT_PRECHARGE_PIN, PinMode::OUTPUT)   \
    DIG_IO_ENTRY(cont_reed_ls,   CONT_REED_LS_PORT,   CONT_REED_LS_PIN,   PinMode::OUTPUT)   \
    DIG_IO_ENTRY(cont_ccs_pos,   CONT_CCS_POS_PORT,   CONT_CCS_POS_PIN,   PinMode::OUTPUT)   \
    DIG_IO_ENTRY(cont_ccs_neg,   CONT_CCS_NEG_PORT,   CONT_CCS_NEG_PIN,   PinMode::OUTPUT)   \
    DIG_IO_ENTRY(hvil_in,        HVIL_IN_PORT,        HVIL_IN_PIN,        PinMode::INPUT_PD) \
    DIG_IO_ENTRY(kl15_in,        KL15_IN_PORT,        KL15_IN_PIN,        PinMode::INPUT_PD)

#endif /* DIGIO_PRJ_H_INCLUDED */
