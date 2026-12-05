// main.c
// Natalie Ko
// nko@g.hmc.edu
// 15 Nov 2026

#include "STM32L432KC.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "main.h"
#include "ILI9341V.h"
#include "sprite.h"
#include "ff.h"
#include "sd.h"
#include "spriteload.h"
#include "mic.h"

static const float whistle_hz[4] = { 697.0f, 770.0f, 852.0f, 941.0f };

#define MIN_ENERGY     5e7f   // below this: treat as silence (set from real readings)
#define DOMINANCE      3.0f   // best tone must be at least 4x the second-best
#define HOLD_BLOCKS    3      // same winner for ~100 ms

static FATFS    fs;
static uint8_t  sprite_buf[10240];
static sprite_t spr;

int main(void) {

    configureFlash();      // 4 wait states: required before running at 80 MHz
    configureClock();      // PLL -> 80 MHz, updates SystemCoreClock

    gpioEnable(GPIO_PORT_A);
    gpioEnable(GPIO_PORT_B);
    gpioEnable(GPIO_PORT_C);

    // SD card deselected before anything uses the shared SPI bus
    pinMode(SD_CE_PIN, GPIO_OUTPUT);
    digitalWrite(SD_CE_PIN, 1);

    RCC->APB2ENR |= (RCC_APB2ENR_TIM16EN);
    initTIM(TIM16);

    RCC->APB2ENR |= (RCC_APB2ENR_SPI1EN);
    // we have 80MHz clock. br set by f_clk/value
    // ILI9341V needs at least 100 ns per clock when writing, so 10 MHz maximum. Read needs 150 ns, so ~6.6 MHz maximum (Section 18.3)
    // br = 0b011 gives 5 MHz -> choosing this bc within bothq
    initSPI(0b011, 0, 0);

    initDisplay();
    delay_millis(TIM16, 10000);

    // send display configured message to FPGA
    sendData(0b0, 0b0, NULL, 0b0, 0b0, 0b0, 0b1, 0b0, 0b00001);

    if (f_mount(&fs, "", 1) != FR_OK) { /* error: card not found or not FAT32 */ }
    if (!sprite_load("TEST.BIN", &spr, sprite_buf, sizeof sprite_buf)) { /* error */ }

    sendData(spr.x, spr.y, sprite_buf, spr.count, spr.width, 1, 0, 1, 0); // write, memory, SPRAM, block 0

    mic_init(whistle_hz, 4);
    volatile uint32_t fpccr = FPU->FPCCR;   // FPU and FPCCR are defined in core_cm4.h (CMSIS)
    (void)fpccr;                            // breakpoint here, then look at fpccr
    float level[4], energy;
    int   candidate = -1, count = 0;
    pinMode(PB3, GPIO_OUTPUT);
    digitalWrite(PB3, 0);
    pinMode(PA9, GPIO_OUTPUT);
    digitalWrite(PA9, 0);

    while (1) {
        if (!mic_read(level, &energy)) continue;          // wait for the next 32.8 ms block

        // strongest and second-strongest tone in this block
        int best = 0;
        for (int t = 1; t < 4; t++) if (level[t] > level[best]) best = t;
        float second = 0.0f;
        for (int t = 0; t < 4; t++) if (t != best && level[t] > second) second = level[t];

        // clear winner only if loud enough and well above the runner-up
        int winner = -1;                                  // -1 = no clear tone
        if (energy > MIN_ENERGY && level[best] > DOMINANCE * second)
            winner = best;

        // require the same winner for HOLD_BLOCKS blocks in a row
        if (winner == candidate) count++;
        else { candidate = winner; count = 1; }

        if (candidate == 0 && count == HOLD_BLOCKS) {
            digitalWrite(PB3, 1);                         // whistle 'candidate' recognized
        }

        if (candidate == 1 && count == HOLD_BLOCKS) {
            digitalWrite(PA9, 1);                         // whistle 'candidate' recognized
        }

        if (candidate == 2 && count == HOLD_BLOCKS) {
        }

        if (candidate == 3 && count == HOLD_BLOCKS) {
        }
    }
}