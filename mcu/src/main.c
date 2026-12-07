// main.c
// Natalie Ko
// nko@g.hmc.edu
// 15 Nov 2026

#include "STM32L432KC.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include "main.h"
#include "ILI9341V.h"
#include "sprite.h"
#include "ff.h"
#include "sd.h"
#include "spriteload.h"
#include "mic.h"
#include "encoder.h"

// The four speeds, in rev/s (measure what's comfortable by hand and adjust)
static const float target_speed[4] = { 0.5f, 1.0f, 1.5f, 2.0f };

static const float whistle_hz[4] = { 680.0f, 747.0f, 820.0f, 905.0f };

static FATFS    fs;

// Function used by printf to send characters to the laptop
int _write(int file, char *ptr, int len) {
  int i = 0;
  for (i = 0; i < len; i++) {
    ITM_SendChar((*ptr++));
  }
  return len;
}

int waiting = 0;         // 1 = between stages: waiting for the player to stop
int rest    = 0;         // blocks the player has been stopped while waiting

int main(void) {

    configureFlash();      // 4 wait states: required before running at 80 MHz
    configureClock();      // PLL -> 80 MHz, updates SystemCoreClock

    gpioEnable(GPIO_PORT_A);
    gpioEnable(GPIO_PORT_B);
    gpioEnable(GPIO_PORT_C);

    pinMode(SOLENOID_PIN, GPIO_OUTPUT);
    digitalWrite(SOLENOID_PIN, 0);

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
    delay_millis(TIM16, 2000);

    f_mount(&fs, "", 1);
    sendBackgroundFill(0x0D);

    //spram_sprite_t slot, decode, wrblue, wrpink, wrpurp, wrblack;
    //loadSprite("DECODE.BIN", &decode);
    //loadSprite("SLOT.BIN",   &slot);       // stored once
    //loadSprite("WRBLUE.BIN", &wrblue);
    //loadSprite("WRPINK.BIN", &wrpink);
    //loadSprite("WRPURP.BIN", &wrpurp);
    //loadSprite("WRBLACK.BIN", &wrblack);
    //loadSprite("DECODE.BIN", &decode);

    //// same SLOT image at four positions: four EBR entries pointing to the same SPRAM data
    //sendEBRData(16, 4, 1, decode.height, decode.width, decode.block, decode.addr, 0x4, 0b0); // sprite 4

    //sendEBRData(16, 40, 1, slot.height, slot.width, slot.block, slot.addr, 0x08, 0b0);  // sprite 0
    //sendEBRData(72, 40, 1, slot.height, slot.width, slot.block, slot.addr, 0x0C, 0b0);  // sprite 1
    //sendEBRData(128, 40, 1, slot.height, slot.width, slot.block, slot.addr, 0x10, 0b0);  // sprite 2
    //sendEBRData(184, 40, 1, slot.height, slot.width, slot.block, slot.addr, 0x14, 0b0);  // sprite 3
    //sendEBRData(16, 96, 1, slot.height, slot.width, slot.block, slot.addr, 0x18, 0b0);  // sprite 0
    //sendEBRData(72, 96, 1, slot.height, slot.width, slot.block, slot.addr, 0x1C, 0b0);  // sprite 1
    //sendEBRData(128, 96, 1, slot.height, slot.width, slot.block, slot.addr, 0x20, 0b0);  // sprite 2
    //sendEBRData(184, 96, 1, slot.height, slot.width, slot.block, slot.addr, 0x24, 0b0);  // sprite 3
    //sendEBRData(16, 152, 1, slot.height, slot.width, slot.block, slot.addr, 0x28, 0b0);  // sprite 0
    //sendEBRData(72, 152, 1, slot.height, slot.width, slot.block, slot.addr, 0x2C, 0b0);  // sprite 1
    //sendEBRData(128, 152, 1, slot.height, slot.width, slot.block, slot.addr, 0x30, 0b0);  // sprite 2
    //sendEBRData(184, 152, 1, slot.height, slot.width, slot.block, slot.addr, 0x34, 0b0);  // sprite 3
    //sendEBRData(16, 208, 1, slot.height, slot.width, slot.block, slot.addr, 0x38, 0b0);  // sprite 0
    //sendEBRData(72, 208, 1, slot.height, slot.width, slot.block, slot.addr, 0x3C, 0b0);  // sprite 1
    //sendEBRData(128, 208, 1, slot.height, slot.width, slot.block, slot.addr, 0x40, 0b0);  // sprite 2
    //sendEBRData(184, 208, 1, slot.height, slot.width, slot.block, slot.addr, 0x44, 0b0);  // sprite 3
    //sendEBRData(16, 264, 1, slot.height, slot.width, slot.block, slot.addr, 0x48, 0b0);  // sprite 0
    //sendEBRData(72, 264, 1, slot.height, slot.width, slot.block, slot.addr, 0x4C, 0b0);  // sprite 1
    //sendEBRData(128, 264, 1, slot.height, slot.width, slot.block, slot.addr, 0x50, 0b0);  // sprite 2
    //sendEBRData(184, 264, 1, slot.height, slot.width, slot.block, slot.addr, 0x54, 0b0);  // sprite 3

    //updateEBRHeader(0b0, 0x00, 0xF800);    // sprites 0-4 on                           // sprites 0 and 1 on

    // send display configured message to FPGA
    sendData(NULL, 0b0, 0b0, 0b1, 0b0, 0b00001, 0b0);

    mic_init(whistle_hz, 4);
    volatile uint32_t fpccr = FPU->FPCCR;   // FPU and FPCCR are defined in core_cm4.h (CMSIS)
    (void)fpccr;                            // breakpoint here, then look at fpccr
    float level[4], energy;
    int   candidate = -1, count = 0;

    encoder_init();

    int   stage    = 0;      // 0-3: whistle 'stage' at target_speed[stage]; 4 = passed
    int lost = 0;            // 1 = player broke off too long: game over
    float speed    = 0.0f;   // latest measured speed
    int   progress = 0;      // blocks held so far in this stage
    int wrong = 0;           // wrong blocks in a row
    int idle  = 0;           // idle blocks in a row

    while (1) {
        float s;
        if (encoder_update(&s)) speed = s;                // new speed every 250 ms

        if (!mic_read(level, &energy)) continue;          // new mic block every 32.8 ms
        if (stage >= 4 || lost) continue;                 // game finished: passed or lost

        // which whistle (if any) is clearly playing
        int best = 0;
        for (int t = 1; t < 4; t++) if (level[t] > level[best]) best = t;
        float second = 0.0f;
        for (int t = 0; t < 4; t++) if (t != best && level[t] > second) second = level[t];
        int winner = -1;
        if (energy > MIN_ENERGY && level[best] > DOMINANCE * second) winner = best;

        // this stage: whistle 'stage' at target_speed[stage]
        float target = target_speed[stage];
        int at_speed = fabsf(speed - target) <= SPEED_TOL * target;       // absolute value

        // speed feedback LEDs: exactly one is on
        int too_slow = speed < target * (1.0f - SPEED_TOL);
        int too_fast = speed > target * (1.0f + SPEED_TOL);

        int ok        = (winner == stage) && at_speed;
        int whistling = (winner >= 0);              // any clear whistle
        int spinning  = (speed > SPIN_MIN);         // motor turning at all

        static int blk = 0;
        if (++blk >= 10) {                         // about 3 lines per second
            blk = 0;
            printf("stage=%d prog=%d/%d wrong=%d/%d idle=%d | ok=%d winner=%d speed=%.2f target=%.2f | E=%.1e lv=%.2f %.2f %.2f %.2f\n",
                   stage, progress, HOLD_COUNT, wrong, WRONG_BLOCKS, idle,
                   ok, winner, speed, target,
                   energy, level[0], level[1], level[2], level[3]);
        }

        if (waiting) {
            if (whistling || spinning) {
                rest = 0;                          // still going: keep waiting for them to stop
            } else if (++rest >= REST_BLOCKS) {
                waiting = 0;                       // stopped long enough: next stage is ready
                printf("Stage %d ready\n", stage);
                // e.g. LED on / show the next stage's whistle on the display
            }
            continue;                              // no progress, no penalties while waiting
        }

        if (ok) {                                   // CORRECT
            progress++;
            wrong = 0;
            idle  = 0;
        } else if (whistling || spinning) {         // WRONG: doing something, but not the right thing
            idle = 0;
            if (++wrong > WRONG_BLOCKS) {
                lost = 1;
                digitalWrite(SOLENOID_PIN, 1);
                printf("LOST at stage %d: wrong for %d ms (winner=%d speed=%.2f)\n",
                       stage, WRONG_MS, winner, speed);
                break;
            }
        } else {                                    // IDLE: not whistling, not spinning
            wrong = 0;
            if (progress > 0 && ++idle > IDLE_BLOCKS) {
                progress = 0;                       // stopped partway: start this stage over
                idle = 0;
            }
        }

        if (progress >= HOLD_COUNT) {
            stage++;
            progress = 0;
            wrong = 0;
            idle = 0;
            if (stage == 4) break;                 // all done: no pause needed
            waiting = 1;                           // pause before the next stage
            rest = 0;
            printf("Stage %d done, stop to continue\n", stage);
        }
    }
}