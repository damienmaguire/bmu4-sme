/*
 * BMU4 Open-SBox — STM32F103RBT6 Clock, AFIO, RTC, NVIC, and DWT Timer Setup
 */
#include "hwinit.h"
#include "hwdefs.h"
#include <libopencm3/cm3/dwt.h>
#include <libopencm3/cm3/nvic.h>
#include <libopencm3/cm3/scb.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/rtc.h>

/* 8 MHz HSE crystal -> 72 MHz SYSCLK, 72 MHz APB2, 36 MHz APB1 */
void clock_setup(void) {
    rcc_clock_setup_pll(&rcc_hse_configs[RCC_CLOCK_HSE8_72MHZ]);

    /* 16 pre-emption priorities, no sub-priorities */
    SCB_AIRCR = SCB_AIRCR_VECTKEY | SCB_AIRCR_PRIGROUP_GROUP16_NOSUB;

    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_GPIOB);
    rcc_periph_clock_enable(RCC_GPIOC);
    rcc_periph_clock_enable(RCC_AFIO);

    rcc_periph_clock_enable(TPL_TX_SPI_RCC); /* SPI1: MC33664 TX master */
    rcc_periph_clock_enable(TPL_RX_SPI_RCC); /* SPI2: MC33664 RX slave  */
    rcc_periph_clock_enable(RCC_DMA1);       /* DMA1 Ch2/3 USART3, Ch4 SPI2 RX */
    rcc_periph_clock_enable(RCC_USART3);     /* Console / WiFi ESP8266 */
    rcc_periph_clock_enable(RCC_TIM4);       /* libopeninv scheduler */
    rcc_periph_clock_enable(RCC_CAN1);       /* ZombieVerter SBox CAN */

    /* Hardware CRC unit is required by libopeninv param_save / canmap */
    rcc_periph_clock_enable(RCC_CRC);
    rcc_periph_clock_enable(RCC_PWR);
    rcc_periph_clock_enable(RCC_BKP);
}

/* Keep SWD enabled (PA13/PA14), free JTAG pins (PA15/PB3/PB4).
 * SPI1, SPI2, CAN1, and USART3 all use their default (non-remapped) pins.
 */
void afio_setup(void) {
    gpio_primary_remap(AFIO_MAPR_SWJ_CFG_JTAG_OFF_SW_ON, 0);
}

/* 1 Hz RTC counter used by libopeninv for CAN timestamps */
void rtc_setup(void) {
    /* HSE / 128 = 62.5 kHz -> prescaler 62499 gives 1 Hz */
    rtc_auto_awake(RCC_HSE, 62499);
    rtc_set_counter_val(0);
}

/* Interrupt priorities */
void nvic_setup(void) {
    nvic_enable_irq(NVIC_TIM4_IRQ);
    nvic_set_priority(NVIC_TIM4_IRQ, 2 << 4);

    /* STM32F103 uses USB_LP_CAN_RX0 and USB_HP_CAN_TX for bxCAN1 */
    nvic_enable_irq(NVIC_USB_LP_CAN_RX0_IRQ);
    nvic_set_priority(NVIC_USB_LP_CAN_RX0_IRQ, 1 << 4);

    nvic_enable_irq(NVIC_USB_HP_CAN_TX_IRQ);
    nvic_set_priority(NVIC_USB_HP_CAN_TX_IRQ, 1 << 4);
}

/* Enable Cortex-M3 DWT cycle counter for accurate microsecond timing
 * (used for MC33664 TPL wake-up pulses and SPI2 RX timeouts).
 */
void dwt_delay_init(void) {
    dwt_enable_cycle_counter();
}

uint32_t micros(void) {
    return dwt_read_cycle_counter() / (SYSCLK_HZ / 1000000UL);
}

void delay_us(uint32_t us) {
    uint32_t start = dwt_read_cycle_counter();
    uint32_t ticks = us * (SYSCLK_HZ / 1000000UL);
    while ((dwt_read_cycle_counter() - start) < ticks) {
        /* busy wait */
    }
}
