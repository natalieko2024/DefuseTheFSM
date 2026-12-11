// game.c
// Natalie Ko
// nko@g.hmc.edu
// 8 Dec 2026
// Helpers for the game in main.c: what's on screen, buttons, Mastermind scoring, losing

#include <stdlib.h>
#include "STM32L432KC.h"
#include "main.h"
#include "sprite.h"
#include "game.h"

static uint16_t header[4];      // copy of the FPGA's 4 header words (1 = sprite on)

// Turn one sprite on or off (rewrites the header word it is in)
void showSprite(int id, int on) {
    uint16_t bit = 0x8000 >> (id % 16);
    if (on) header[id / 16] |=  bit;
    else    header[id / 16] &= ~bit;
    updateEBRHeader(0b0, (uint8_t)(id / 16), header[id / 16]);
}

// Turn every sprite off (background only)
void hideAllSprites(void) {
    for (uint8_t w = 0; w < 4; w++) {
        header[w] = 0;
        updateEBRHeader(0b0, w, 0x0000);
    }
}

// Draw sprite s for entry id at (x, y), at any scale (0 = 1x, 1 = 2x, 2 = 4x ...)
void placeSpriteScaled(int id, uint8_t x, uint16_t y, uint8_t scale, const spram_sprite_t *s) {
    sendEBRData(x, y, scale, s->height, s->width, s->block, s->addr, (uint8_t)(0x04 + 4 * id), 0b0);
}

// Draw sprite s for entry id at (x, y), scale 2
void placeSprite(int id, uint8_t x, uint16_t y, const spram_sprite_t *s) {
    placeSpriteScaled(id, x, y, 2, s);
}

// Show a number as "d.dd" at (x, y) using entries first_id ... first_id+3 (digit, point, digit, digit).
// *shown remembers the last value drawn, so nothing is sent if it hasn't changed.
void showNumber(int first_id, uint8_t x, uint16_t y, float v, int *shown) {
    if (v < 0.0f) v = 0.0f;
    if (v > 9.99f) v = 9.99f;
    int hundredths = (int)(v * 100.0f + 0.5f);
    if (hundredths == *shown) return;
    *shown = hundredths;

    placeSprite(first_id,     x,      y, &digit[hundredths / 100]);       // ones
    placeSprite(first_id + 1, x + 16, y, &dot);                           // .
    placeSprite(first_id + 2, x + 24, y, &digit[(hundredths / 10) % 10]); // tenths
    placeSprite(first_id + 3, x + 40, y, &digit[hundredths % 10]);        // hundredths
}

// Clear the screen and show one end message (win or lose) in the middle
void showEnd(const spram_sprite_t *s) {
    hideAllSprites();
    placeSprite(ID_END, (240 - 4 * s->width) / 2, (320 - 4 * s->height) / 2, s);   // scale 2: 4 display px per sprite px
    showSprite(ID_END, 1);
}

// Board images for each colour (index = BLUE / PURP / PINK / BLACK)
const spram_sprite_t *const pending[4] = { &pnblue,  &pnpurp,  &pnpink,  &pnblack  };
const spram_sprite_t *const green[4]   = { &gdblue,  &gdpurp,  &gdpink,  &gdblack  };
const spram_sprite_t *const yellow[4]  = { &misblue, &mispurp, &mispink, &misblack };
const spram_sprite_t *const red[4]     = { &wrblue,  &wrpurp,  &wrpink,  &wrblack  };

static const int btn_pin[4] = { BTN_BLUE_PIN, BTN_PURP_PIN, BTN_PINK_PIN, BTN_BLACK_PIN };

// Input with the internal pull-up on (reads 1 when nothing pulls it low)
void inputPullup(int pin) {
    GPIO_TypeDef *port = (pin < 16) ? GPIOA : GPIOB;
    int n = gpioPinOffset(pin);
    pinMode(pin, GPIO_INPUT);
    port->PUPDR = (port->PUPDR & ~(0b11u << (2 * n))) | (0b01u << (2 * n));
}

// BUTTON DEBOUNCE BASED ON RAI's LAB 4

// Button debounce: each button's input is shifted into a 32-bit register once per ms
// (SysTick COUNTFLAG). All 0s = held down for 32 ms = pressed; all 1s = released for 32 ms.
// status: 0 = released, 1 = press registered (not yet used), 2 = press used, waiting for release
static uint32_t btn_buf[4]    = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
static int      btn_status[4] = { 0, 0, 0, 0 };

// Buttons as inputs with pull-ups, and SysTick as a free-running 1 ms tick (no interrupt)
void initButtons(void) {
    for (int b = 0; b < 4; b++) inputPullup(btn_pin[b]);

    SysTick->LOAD = SystemCoreClock / 1000 - 1;          // 1 ms at 80 MHz
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
}

// Sample all buttons once per ms and update their debounce state
static void updateButtons(void) {
    if (!((SysTick->CTRL >> 16) & 0b1)) return;          // COUNTFLAG: 1 ms passed (reading clears it)

    for (int b = 0; b < 4; b++) {
        btn_buf[b] = (btn_buf[b] << 1) | (uint32_t)digitalRead(btn_pin[b]);   // pressed = 0
        if (btn_status[b] == 0) {
            btn_status[b] = (btn_buf[b] == 0x00000000);   // held for 32 ms: press registered
        } else if (btn_status[b] == 2 && btn_buf[b] == 0xFFFFFFFF) {
            btn_status[b] = 0;                            // released for 32 ms: ready again
        }
    }
}

// Wait for one debounced button press. Returns the colour (BLUE ... BLACK).
// The same button can't count again until it has been released.
int waitButton(void) {
    while (1) {
        updateButtons();
        for (int b = 0; b < 4; b++) {
            if (btn_status[b] == 1) {
                btn_status[b] = 2;                        // press used
                return b;
            }
        }
    }
}

// Random order generator of the 4 colours
void makeSecret(int secret[4]) {
    // seed random number generator
    srand(TIM15->CNT ^ ((uint32_t)TIM16->CNT << 16));
    // start in order, then implement Fisher–Yates shuffle, aparently it will give us equal chance of all 24 combos
    for (int i = 0; i < 4; i++) secret[i] = i;
    for (int i = 3; i > 0; i--) {                        // shuffle
        int j = rand() % (i + 1);
        int t = secret[i]; secret[i] = secret[j]; secret[j] = t;
    }
}

// Score each guess: 2 = green, 1 = yellow, 0 = red
void score(const int secret[4], const int guess[4], int result[4]) {
    int used[4] = { 0 };                                 // secret positions already matched

    for (int i = 0; i < 4; i++) {                        // greens first
        result[i] = (guess[i] == secret[i]) ? 2 : 0;
        if (result[i] == 2) used[i] = 1;
    }
    for (int i = 0; i < 4; i++) {                        // then yellows
        if (result[i] == 2) continue;
        for (int j = 0; j < 4; j++) {
            if (!used[j] && guess[i] == secret[j]) {
                result[i] = 1;
                used[j] = 1;
                break;
            }
        }
    }
}

// Losing logic
// Trigger solenoid and stop
// Turn it off to prevent continuous current draw
void lose(void) {
    showEnd(&youlost);                    // "YOU BLEW UP..."
    digitalWrite(SOLENOID_PIN, 1);
    delay_millis(TIM16, 5000);
    digitalWrite(SOLENOID_PIN, 0);

    while (1);
}
