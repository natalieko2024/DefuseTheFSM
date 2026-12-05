// STM32F401RE_TIM.c
// TIM functions

#include "STM32L432KC_TIM.h"
#include "STM32L432KC_RCC.h"

void initTIM(TIM_TypeDef * TIMx){
  TIMx->PSC = (uint32_t)(SystemCoreClock / 10000) - 1;   // 10 kHz tick (0.1 ms)
  TIMx->EGR |= 1;
  TIMx->CR1 |= 1;
}

void delay_millis(TIM_TypeDef * TIMx, uint32_t ms){
  while (ms > 0) {                                        // ARR is 16-bit: max 6553 ms per chunk
    uint32_t chunk = (ms > 6000) ? 6000 : ms;
    TIMx->ARR = chunk * 10;
    TIMx->EGR |= 1;
    TIMx->SR &= ~(0x1);
    TIMx->CNT = 0;
    while(!(TIMx->SR & 1));
    ms -= chunk;
  }
}