#include "system_clock.h"
#include "stm32f1xx.h"

uint32_t SystemCoreClock = SYSTEM_CORE_CLOCK_HZ;

void SystemInit(void)
{
    uint32_t timeout = 0x50000;

    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY))
    {
        if (--timeout == 0)
        {
            SystemCoreClock = 8000000UL;
            return;
        }
    }

    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

    /* HSE 8 MHz，PLL 倍频后 APB1 为 36 MHz，ADC 为 12 MHz。 */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2 |
                   RCC_CFGR_ADCPRE | RCC_CFGR_PLLSRC | RCC_CFGR_PLLXTPRE |
                   RCC_CFGR_PLLMULL);
    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_ADCPRE_DIV6 |
                 RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9;

    RCC->CR |= RCC_CR_PLLON;
    while (0 == (RCC->CR & RCC_CR_PLLRDY))
    {
    }

    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL)
    {
    }

    SystemCoreClock = SYSTEM_CORE_CLOCK_HZ;

    SCB->VTOR = FLASH_BASE;
}

void delay_ms(uint32_t ms)
{
    while (ms--)
    {
        for (volatile uint32_t i = 0; i < 9000; i++)
        {
            __NOP();
        }
    }
}
