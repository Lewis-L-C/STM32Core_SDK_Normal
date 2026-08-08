#ifndef __DELAY_H
#define __DELAY_H

#include "stm32f10x.h"

extern volatile uint32_t g_uiSysTick;

void SysTick_Init(void);
void delay_ms(uint16_t nms);
void delay_us(uint16_t nus);

#endif
