// STM32F401RE_RCC.c
// Source code for RCC functions

#include "STM32L432KC_RCC.h"

void configurePLL() {
   // 80 MHz = 4 MHz (MSI) / M(1) * N(40) / R(2); PLL input stays at 4 MHz (in spec: 4-16 MHz)
   RCC->CR &= ~RCC_CR_PLLON;                        // turn off PLL
   while (RCC->CR & RCC_CR_PLLRDY);                 // wait until it's off

   RCC->PLLCFGR = (RCC->PLLCFGR & ~(RCC_PLLCFGR_PLLSRC | RCC_PLLCFGR_PLLM |
                                    RCC_PLLCFGR_PLLN   | RCC_PLLCFGR_PLLR))
                | RCC_PLLCFGR_PLLSRC_MSI
                | (0U  << RCC_PLLCFGR_PLLM_Pos)     // M = 1
                | (40U << RCC_PLLCFGR_PLLN_Pos)     // N = 40
                | (0U  << RCC_PLLCFGR_PLLR_Pos)     // R = 2
                | RCC_PLLCFGR_PLLREN;

   RCC->CR |= RCC_CR_PLLON;
   while (!(RCC->CR & RCC_CR_PLLRDY));              // wait for lock
}

void configureClock(){
  // Configure and turn on PLL
  configurePLL();

  // Select PLL as clock source
  RCC->CFGR = RCC_CFGR_SW_PLL | (RCC->CFGR & ~RCC_CFGR_SW);
  while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);

  SystemCoreClockUpdate();
}