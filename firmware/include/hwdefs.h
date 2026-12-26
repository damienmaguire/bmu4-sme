/*
 * BMU4 Open-SBox — Hardware Configuration for libopeninv (STM32F103RBT6)
 */
#ifndef HWDEFS_H_INCLUDED
#define HWDEFS_H_INCLUDED

#include "board_pins.h"

/* System clocks: 8 MHz HSE -> 72 MHz SYSCLK, APB2 = 72 MHz, APB1 = 36 MHz */
#define SYSCLK_HZ             72000000UL
#define PERIPH_CLK            ((uint32_t)36000000) /* APB1 clock for libopeninv */

/* libopeninv terminal on USART3 (PB10 TX / PB11 RX, DMA1 Ch2/Ch3).
 * Because SPI1 TX is polled (no DMA), DMA1 Ch2 and Ch3 stay dedicated to USART3.
 * SPI2 RX uses DMA1 Ch4, so there are zero DMA channel conflicts.
 */
#define USART_BAUDRATE        115200
#define TERM_USART            USART3
#define TERM_USART_TXPORT     GPIOB
#define TERM_USART_TXPIN      GPIO_USART3_TX
#define TERM_USART_DR         USART3_DR
#define TERM_USART_DMARX      DMA_CHANNEL3
#define TERM_USART_DMATX      DMA_CHANNEL2
#define TERM_BUFSIZE          128

/* STM32F103RBT6 (medium-density, 128 KiB flash) has 1 KiB flash pages.
 * libopeninv counts pages down from the top of flash:
 *   Page 1 (0x0801FC00): saved parameters
 *   Page 2 (0x0801F800): saved CAN1 map
 * stm32_f103rb.ld caps the application at 124 KiB (0x0801F000) to stay clear.
 */
#define FLASH_PAGE_SIZE       1024
#define PARAM_BLKNUM          1
#define PARAM_BLKSIZE         FLASH_PAGE_SIZE
#define CAN1_BLKNUM           2

#endif /* HWDEFS_H_INCLUDED */
