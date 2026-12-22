#ifndef __SYSTEM_CLOCK_H__
#define __SYSTEM_CLOCK_H__

#include <stdint.h>

#define SYSTEM_CORE_CLOCK_HZ    72000000UL

extern uint32_t SystemCoreClock;

void SystemInit(void);

void delay_ms(uint32_t ms);

#endif
