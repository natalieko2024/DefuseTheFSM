// encoder.c
// Natalie Ko
// nko@g.hmc.edu
// 5 Dec 2026
// Functions to get quadrature motor encoder speed

#include "STM32L432KC.h"
#include "encoder.h"

static volatile int edge_count;

void EXTI9_5_IRQHandler(void) {
    // Check that the rising or falling edge of encoder A was what triggered our interrupt
    if (EXTI->PR1 & (1 << gpioPinOffset(ENCODER_A_PIN))){
        // If so, clear the interrupt (NB: Write 1 to reset.)
        EXTI->PR1 = (1 << gpioPinOffset(ENCODER_A_PIN));

        // Increment count of how many rising edges we have seen
        edge_count++;
    }

    // Check that the rising edge of encoder B was what triggered our interrupt
    if (EXTI->PR1 & (1 << gpioPinOffset(ENCODER_B_PIN))){
        // If so, clear the interrupt (NB: Write 1 to reset.)
        EXTI->PR1 = (1 << gpioPinOffset(ENCODER_B_PIN));

        // Increment count of how many rising edges we have seen
        edge_count++;
    }
}

static void exti_select_port_a(int pin) {
    int line = gpioPinOffset(pin);                        // EXTI line = pin number in its port
    SYSCFG->EXTICR[line / 4] &= ~(0x7U << (4 * (line % 4)));   // port A = 0b000
}

void encoder_init(void) {
    // Enable encoder pins as inputs
    gpioEnable(GPIO_PORT_A);
    pinMode(ENCODER_A_PIN, GPIO_INPUT);
    pinMode(ENCODER_B_PIN, GPIO_INPUT);
    // Both pins either pull-up or pull-down so their "logic levels" are the same
    GPIOA->PUPDR |= (0b01 << 2*gpioPinOffset(ENCODER_A_PIN)); // Set PA6 as pull-up (PUPD6 = 01)
    GPIOA->PUPDR |= (0b01 << 2*gpioPinOffset(ENCODER_B_PIN)); // Set PA9 as pull-up (PUPD9 = 01)

    // Initialize timers: TIM15 counts 10 kHz ticks, so 10000 ticks = 1 s
    RCC->APB2ENR |= (0b01 << 16); // TIM15EN
    SPEED_TIM->PSC = (SystemCoreClock / 10000) - 1;
    SPEED_TIM->ARR = 0xFFFF;      // free-running; we reset CNT ourselves
    SPEED_TIM->EGR |= 1;          // load the prescaler
    SPEED_TIM->CR1 |= 1;          // start

    // Enable SYSCFG clock domain in RCC
    RCC->APB2ENR |= (1 << 0); // SYSCFGEN
    // Configure EXTICR for the input button interrupt
    exti_select_port_a(ENCODER_A_PIN);
    exti_select_port_a(ENCODER_B_PIN);

    __NVIC_SetPriority(EXTI9_5_IRQn, 2);

    // Configure interrupt for both rising and falling edge for both encoder pins
    EXTI->IMR1 |= (1 << gpioPinOffset(ENCODER_A_PIN));   // Configure mask bit
    EXTI->FTSR1 |= (1 << gpioPinOffset(ENCODER_A_PIN)); // Enable falling edge trigger
    EXTI->RTSR1 |= (1 << gpioPinOffset(ENCODER_A_PIN));  // Enable rising edge trigger

    EXTI->IMR1 |= (1 << gpioPinOffset(ENCODER_B_PIN));   // Configure mask bit
    EXTI->FTSR1 |= (1 << gpioPinOffset(ENCODER_B_PIN)); // Enable falling edge trigger
    EXTI->RTSR1 |= (1 << gpioPinOffset(ENCODER_B_PIN));  // Enable rising edge trigger

    // Turn on EXTI interrupt in NVIC_ISER (EXTI9_5 is IRQ 23)
    NVIC->ISER[0] |= (1 << 23);   
}

int encoder_update(float *speed) {
    if (SPEED_TIM->CNT < SPEED_WINDOW_TICKS) return 0;   // window not over yet
    SPEED_TIM->CNT = 0;

    NVIC_DisableIRQ(EXTI9_5_IRQn);                       // read and reset together
    int n = edge_count;
    edge_count = 0;
    NVIC_EnableIRQ(EXTI9_5_IRQn);

    // edges -> revolutions in this window -> rev/s
    *speed = ((float)n / 4.0f / ROTATION) * (10000.0f / SPEED_WINDOW_TICKS);
    return 1;
}
