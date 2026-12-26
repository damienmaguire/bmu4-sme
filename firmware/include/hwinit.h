/*
 * BMU4 Open-SBox — Low-level STM32F103RBT6 hardware setup
 */
#ifndef HWINIT_H_INCLUDED
#define HWINIT_H_INCLUDED

#include <stdint.h>

void clock_setup(void);
void afio_setup(void);
void rtc_setup(void);
void nvic_setup(void);
void dwt_delay_init(void);
void delay_us(uint32_t us);
uint32_t micros(void);

#endif /* HWINIT_H_INCLUDED */
