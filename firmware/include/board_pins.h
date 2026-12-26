/*
 * BMU4 Open-SBox — Board Pin Map for BMU_Logic_V1 (STM32F103RBT6, LQFP-64)
 *
 * This file keeps every board pin in one place.
 *
 * Section 1: Verified directly from Damien's BMU_Logic_V1 KiCad schematic.
 * Section 2: Stubbed contactor, reed, HVIL, and KL15 pins waiting on Bob's
 *            updated BMU_Logic_V1 schematic (NCV8402ADDR2G + J4 + HVIL/KL15).
 *
 * When Bob's final pin map lands, ONLY Section 2 (and digio_prj.h if pin
 * modes/polarity change) needs to be updated.
 */
#ifndef BOARD_PINS_H_INCLUDED
#define BOARD_PINS_H_INCLUDED

#include <libopencm3/stm32/gpio.h>

/* =========================================================================
 * Section 1: Verified BMU_Logic_V1 Schematic Pins
 * ========================================================================= */

/* MC33664ATL1EG (IC7) — TPL Master TX on SPI1 (no remap)
 *   PA4 = CSB_TX  (software GPIO, also used for us wake-up pulses)
 *   PA5 = SCLK_TX (SPI1_SCK,  CPOL=0 CPHA=1, 1.125 MHz = 72 MHz / 64)
 *   PA7 = DATA_TX (SPI1_MOSI)
 */
#define TPL_TX_SPI            SPI1
#define TPL_TX_SPI_RCC        RCC_SPI1
#define TPL_TX_PORT           GPIOA
#define TPL_TX_CSB_PIN        GPIO4
#define TPL_TX_SCK_PIN        GPIO5
#define TPL_TX_MOSI_PIN       GPIO7

/* MC33664ATL1EG (IC7) — TPL Slave RX on SPI2 (clocked back by MC33664)
 *   PB12 = CSB_RX  (hardware NSS, SSM=0)
 *   PB13 = SCLK_RX (SPI2_SCK,  CPOL=0 CPHA=1, ~2 MHz from MC33664)
 *   PB15 = DATA_RX (SPI2_MOSI, slave receive input)
 *   DMA  = DMA1 Channel 4 (SPI2_RX)
 */
#define TPL_RX_SPI            SPI2
#define TPL_RX_SPI_RCC        RCC_SPI2
#define TPL_RX_PORT           GPIOB
#define TPL_RX_CSB_PIN        GPIO12
#define TPL_RX_SCK_PIN        GPIO13
#define TPL_RX_DATA_PIN       GPIO15
#define TPL_RX_DMA            DMA1
#define TPL_RX_DMA_CH         DMA_CHANNEL4

/* MC33664ATL1EG (IC7) — Control Pins
 *   PB0 = TPL_EN   (active-high enable to MC33664)
 *   PB1 = TPL_INTB (active-low interrupt from MC33664, input with pull-up)
 */
#define TPL_EN_PORT           GPIOB
#define TPL_EN_PIN            GPIO0
#define TPL_INTB_PORT         GPIOB
#define TPL_INTB_PIN          GPIO1

/* CAN1 (IC6 = SN65HVD230) — 500 kbps bxCAN (no remap)
 *   PA11 = CAN_RX
 *   PA12 = CAN_TX
 */
#define CAN1_PORT             GPIOA
#define CAN1_RX_PIN           GPIO11
#define CAN1_TX_PIN           GPIO12

/* Console / WiFi ESP8266 (J2) — USART3 (no remap, DMA1 Ch2 TX / Ch3 RX)
 *   PB10 = USART3_TX
 *   PB11 = USART3_RX
 */
#define CONSOLE_PORT          GPIOB
#define CONSOLE_TX_PIN        GPIO10
#define CONSOLE_RX_PIN        GPIO11

/* Activity LED (D3) — active-low
 *   PC13 = ACT_LED
 */
#define ACT_LED_PORT          GPIOC
#define ACT_LED_PIN           GPIO13

/* =========================================================================
 * Section 2: Stubbed Contactor, Reed, HVIL, and KL15 Pins
 *
 * TODO(Bob): update from final BMU_Logic_V1 schematic once the two
 * NCV8402ADDR2G dual low-side drivers, J4 contactor header, HVIL sense,
 * and KL15 ignition sense are wired to the STM32F103RBT6.
 *
 * Default stub pins below are unused PC6..PC11 on LQFP-64 so they never
 * collide with SPI1, SPI2, CAN1, USART3, SWD (PA13/PA14), or PC13 LED.
 * ========================================================================= */

// TODO(Bob): update from final BMU_Logic_V1 schematic (NCV8402D output -> Main Pos coil)
#define CONT_MAIN_POS_PORT    GPIOC
#define CONT_MAIN_POS_PIN     GPIO6

// TODO(Bob): update from final BMU_Logic_V1 schematic (NCV8402D output -> Main Neg coil)
#define CONT_MAIN_NEG_PORT    GPIOC
#define CONT_MAIN_NEG_PIN     GPIO7

// TODO(Bob): update from final BMU_Logic_V1 schematic (NCV8402D output -> Precharge coil)
#define CONT_PRECHARGE_PORT   GPIOC
#define CONT_PRECHARGE_PIN    GPIO8

// TODO(Bob): update from final BMU_Logic_V1 schematic (NCV8402D output -> Reed switch low-side)
#define CONT_REED_LS_PORT     GPIOC
#define CONT_REED_LS_PIN      GPIO9

// TODO(Bob): update from final BMU_Logic_V1 schematic (3rd NCV8402D output -> CCS+ fast-charge coil)
#define CONT_CCS_POS_PORT     GPIOC
#define CONT_CCS_POS_PIN      GPIO0

// TODO(Bob): update from final BMU_Logic_V1 schematic (3rd NCV8402D output -> CCS- fast-charge coil)
#define CONT_CCS_NEG_PORT     GPIOC
#define CONT_CCS_NEG_PIN      GPIO1

// TODO(Bob): update from final BMU_Logic_V1 schematic (HVIL interlock loop input)
#define HVIL_IN_PORT          GPIOC
#define HVIL_IN_PIN           GPIO10

// TODO(Bob): update from final BMU_Logic_V1 schematic (KL15 / ignition 12V sense input)
#define KL15_IN_PORT          GPIOC
#define KL15_IN_PIN           GPIO11

#endif /* BOARD_PINS_H_INCLUDED */
