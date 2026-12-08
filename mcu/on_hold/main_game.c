// main.c
// Natalie Ko
// nko@g.hmc.edu
// 15 Nov 2026
//
// Game: three puzzles in a row. Losing any of them fires the solenoid.
//   1. Colours  - Mastermind with 4 colour buttons, 5 guesses
//   2. Whistles - whistle + motor speed for each of the 4 colours, in the puzzle-1 order
//   3. Red wire - pull the wire within 5 seconds
// Screen, button and scoring helpers are in game.c

#include "STM32L432KC.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include "main.h"
#include "ILI9341V.h"
#include "sprite.h"
#include "game.h"
#include "mic.h"
#include "encoder.h"

// The four speeds, in rev/s (measure what's comfortable by hand and adjust)
static const float target_speed[4] = { 1.5f, 1.5f, 2.0f, 2.5f };

// One whistle per colour (BLUE, PURP, PINK, BLACK)
static const float whistle_hz[4] = { 697.0f, 767.0f, 844.0f, 910.0f };

// printf goes out on USART2 (PA2 TX) to the ST-LINK's virtual COM port: open the board's
// serial port on the laptop at 115200 baud. Works with or without the debugger.
static USART_TypeDef *debug_uart = 0;

// Function used by printf to send characters to the laptop
int _write(int file, char *ptr, int len) {
  for (int i = 0; i < len; i++) {
    if (debug_uart) {
      if (ptr[i] == '\n') sendChar(debug_uart, '\r');   // terminals want \r\n
      sendChar(debug_uart, ptr[i]);
    }
    ITM_SendChar(ptr[i]);                                // still works in the debugger's SWO view
  }
  return len;
}

int main(void) {

    configureFlash();      // 4 wait states: required before running at 80 MHz
    configureClock();      // PLL -> 80 MHz, updates SystemCoreClock

    debug_uart = initUSART(USART2_ID, 115200);   // printf -> ST-LINK virtual COM port
    printf("\nBoot\n");

    gpioEnable(GPIO_PORT_A);
    gpioEnable(GPIO_PORT_B);
    gpioEnable(GPIO_PORT_C);

    pinMode(SOLENOID_PIN, GPIO_OUTPUT);
    digitalWrite(SOLENOID_PIN, 0);

    initButtons();

    RCC->APB2ENR |= (RCC_APB2ENR_TIM16EN);
    initTIM(TIM16);

    RCC->APB2ENR |= (RCC_APB2ENR_SPI1EN);
    // we have 80MHz clock. br set by f_clk/value
    // ILI9341V needs at least 100 ns per clock when writing, so 10 MHz maximum. Read needs 150 ns, so ~6.6 MHz maximum (Section 18.3)
    // br = 0b011 gives 5 MHz -> choosing this bc within both
    initSPI(0b011, 0, 0);
    inputPullup(WIRE_IN_PIN);    // after initSPI: takes PB4 back from SPI MISO

    initDisplay();
    delay_millis(TIM16, 2000);

    hideAllSprites();
    sendBackgroundFill(0x0F);
    initSprites();               // loads every sprite into SPRAM and sets up all entries
    hideAllSprites();
    showSprite(ID_TITLE, 1);     // puzzle 1 shows its own rows

    // send display configured message to FPGA
    sendData(NULL, 0b0, 0b0, 0b1, 0b0, 0b00001, 0b0);

    mic_init(whistle_hz, 4);
    encoder_init();              // also starts TIM15, used to seed the random colour order

    // =======================================================================
    // PUZZLE 1: colours (Mastermind). 4 presses per row, 5 rows.
    // =======================================================================

    int secret[4];               // colour order to find (also the whistle order for puzzle 2)
    int have_secret = 0;
    int solved = 0;

    for (int r = 0; r < MAX_GUESSES && !solved; r++) {
        for (int c = 0; c < 4; c++) showSprite(ID_BOARD(r, c), 1);   // new row of empty slots

        int guess[4], result[4];
        for (int c = 0; c < 4; c++) {
            guess[c] = waitButton();
            if (!have_secret) { makeSecret(secret); have_secret = 1; }   // random, chosen at first press
            setSlot(r, c, pending[guess[c]]);                        // show what was entered
        }

        score(secret, guess, result);
        int greens = 0;
        for (int c = 0; c < 4; c++) {
            int g = guess[c];
            setSlot(r, c, result[c] == 2 ? green[g] : result[c] == 1 ? yellow[g] : red[g]);
            if (result[c] == 2) greens++;
        }
        printf("guess %d: %d %d %d %d -> %d green\n", r + 1, guess[0], guess[1], guess[2], guess[3], greens);

        solved = (greens == 4);
    }
    if (!solved) lose();

    printf("Colours solved: %d %d %d %d\n", secret[0], secret[1], secret[2], secret[3]);
    delay_millis(TIM16, 2000);   // let them see the all-green row

    // =======================================================================
    // PUZZLE 2: whistle + motor speed. Stage k = whistle for colour secret[k]
    //           at target_speed[k].
    // =======================================================================

    float level[4], energy, s;
    float speed    = 0.0f;   // latest measured speed
    int   stage    = 0;      // 0-3
    int   progress = 0;      // blocks held so far in this stage
    int   wrong    = 0;      // wrong blocks in a row
    int   idle     = 0;      // idle blocks in a row
    int   waiting  = 0;      // 1 = between stages: waiting for the player to stop
    int   rest     = 0;      // blocks the player has been stopped while waiting
    int   shown_fb = -1;     // speed message on screen (ID_SLOW / ID_FAST / ID_HOLDIT), -1 = none
    int   shown_now  = -1;   // speed values on screen (hundredths), -1 = not drawn yet
    int   shown_goal = -1;

    hideAllSprites();

    // speed readout: labels, then both numbers
    placeSprite(ID_LBL_NOW,  NUM_X - 8 - 60, NOW_Y,  &lblnow);    // "NOW"  is 60 px wide
    placeSprite(ID_LBL_GOAL, NUM_X - 8 - 68, GOAL_Y, &lblgoal);   // "GOAL" is 68 px wide
    showNumber(ID_NOW,  NOW_Y,  speed,           &shown_now);
    showNumber(ID_GOAL, GOAL_Y, target_speed[0], &shown_goal);
    showSprite(ID_LBL_NOW, 1);
    showSprite(ID_LBL_GOAL, 1);
    for (int i = 0; i < 4; i++) { showSprite(ID_NOW + i, 1); showSprite(ID_GOAL + i, 1); }

    // first stage: its colour and "STAGE 1"
    placeSprite(ID_COLOR, COLOR_X, COLOR_Y, pending[secret[0]]);
    showSprite(ID_COLOR, 1);
    showSprite(ID_STG(0), 1);

    while (stage < 4) {
        if (encoder_update(&s)) {                         // new speed every 250 ms
            speed = s;
            showNumber(ID_NOW, NOW_Y, speed, &shown_now);
        }
        if (!mic_read(level, &energy)) continue;          // new mic block every 32.8 ms

        // which whistle (if any) is clearly playing
        int best = 0;
        for (int t = 1; t < 4; t++) if (level[t] > level[best]) best = t;
        float second = 0.0f;
        for (int t = 0; t < 4; t++) if (t != best && level[t] > second) second = level[t];
        int winner = -1;
        if (energy > MIN_ENERGY && level[best] > DOMINANCE * second) winner = best;

        // this stage: the colour at position 'stage' of the secret, at target_speed[stage]
        int   want     = secret[stage];
        float target   = target_speed[stage];
        int   at_speed = fabsf(speed - target) <= SPEED_TOL * target;
        int   too_slow = speed < target * (1.0f - SPEED_TOL);
        int   too_fast = speed > target * (1.0f + SPEED_TOL);

        int ok        = (winner == want) && at_speed;
        int whistling = (winner >= 0);              // any clear whistle
        int spinning  = (speed > SPIN_MIN);         // motor turning at all

        static int blk = 0;
        if (++blk >= 10) {                          // about 3 lines per second
            blk = 0;
            printf("stage=%d want=%d prog=%d/%d wrong=%d/%d idle=%d | ok=%d winner=%d speed=%.2f target=%.2f\n",
                   stage, want, progress, HOLD_COUNT, wrong, WRONG_BLOCKS, idle,
                   ok, winner, speed, target);
        }

        if (waiting) {
            if (whistling || spinning) {
                rest = 0;                           // still going: keep waiting for them to stop
            } else if (++rest >= REST_BLOCKS) {
                waiting = 0;                        // next stage is ready
                showSprite(ID_DONE(stage - 1), 0);
                placeSprite(ID_COLOR, COLOR_X, COLOR_Y, pending[secret[stage]]);
                showSprite(ID_COLOR, 1);
                showNumber(ID_GOAL, GOAL_Y, target_speed[stage], &shown_goal);
                showSprite(ID_STG(stage), 1);
            }
            continue;                               // no progress, no penalties while waiting
        }

        // speed message: change it only when it changes
        int fb = too_slow ? ID_SLOW : too_fast ? ID_FAST : ID_HOLDIT;
        if (fb != shown_fb) {
            if (shown_fb >= 0) showSprite(shown_fb, 0);
            showSprite(fb, 1);
            shown_fb = fb;
        }

        if (ok) {                                   // CORRECT
            progress++;
            wrong = 0;
            idle  = 0;
        } else if (whistling || spinning) {         // WRONG: doing something, but not the right thing
            idle = 0;
            if (++wrong > WRONG_BLOCKS) {
                printf("LOST at stage %d: wrong for %d ms (winner=%d speed=%.2f)\n",
                       stage, WRONG_MS, winner, speed);
                lose();
            }
        } else {                                    // IDLE: not whistling, not spinning
            wrong = 0;
            if (progress > 0 && ++idle > IDLE_BLOCKS) {
                progress = 0;                       // stopped partway: start this stage over
                idle = 0;
            }
        }

        if (progress >= HOLD_COUNT) {               // stage done
            showSprite(ID_STG(stage), 0);
            showSprite(ID_COLOR, 0);
            showSprite(shown_fb, 0);
            shown_fb = -1;
            showSprite(ID_DONE(stage), 1);          // "STAGE x DONE"
            printf("Stage %d done\n", stage + 1);

            stage++;
            progress = 0;
            wrong = 0;
            idle = 0;
            waiting = 1;                            // pause before the next stage
            rest = 0;
        }
    }
    delay_millis(TIM16, 2000);                      // let them read "STAGE 4 DONE"

    // =======================================================================
    // PUZZLE 3: red wire. Pull it out within WIRE_MS.
    // =======================================================================

    hideAllSprites();
    showSprite(ID_REDWIRE, 1);

    int pulled = 0;
    for (int t = 0; t < WIRE_MS / 10 && !pulled; t++) {
        pulled = (digitalRead(WIRE_IN_PIN) == 1);       // wire pulled out: pin pulled up
        delay_millis(TIM16, 10);
    }
    if (!pulled) lose();

    printf("DEFUSED\n");
    hideAllSprites();
    while (1);
}
