// game.h
// Natalie Ko
// nko@g.hmc.edu
// 8 Dec 2026
// Helpers for the game in main.c: what's on screen, buttons, Mastermind scoring, losing

#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "sprite.h"

// Colours: button, whistle and sprite tables all use this order
enum { BLUE, PURP, PINK, BLACK };

// ---------------- Sprites on screen ----------------

// Sprite numbers (EBR entry 0x04 + 4*n), as set up by initSprites() in sprite.c
#define ID_TITLE        0
#define ID_BOARD(r, c)  (1 + 4 * (r) + (c))   // r = row 0-4, c = column 0-3
#define ID_START        21
#define ID_REDWIRE      22
#define ID_DONE(k)      (23 + (k))            // k = 0-3: 1DONE ... 4DONE
#define ID_STG(k)       (27 + (k))            // k = 0-3: STG1 ... STG4
#define ID_SLOW         31
#define ID_FAST         32
#define ID_HOLDIT       33
#define ID_COLOR        34                    // puzzle 2: colour of the current stage
#define ID_LBL_NOW      35                    // "NOW"
#define ID_LBL_GOAL     36                    // "GOAL"
#define ID_NOW          37                    // 37-40: current speed  d . d d
#define ID_GOAL         41                    // 41-44: target speed   d . d d
#define ID_DBG_LEVEL(i) (37 + 4 * (i))        // mic debug: level of whistle i, 4 entries each (37-52)
#define ID_DBG_ENERGY   53                    // mic debug: log10(energy), 53-56
#define ID_DBG_KEY(i)   (57 + (i))            // mic debug: small colour square next to each level (57-60)

// Puzzle 2 screen layout (display pixels, scale 2 = each sprite pixel is 4x4)
#define COLOR_X         100                   // 40x40 colour square, centred
#define COLOR_Y         64
#define NUM_X           136                   // left edge of both speed numbers
#define NOW_Y           228
#define GOAL_Y          256

// Board images for each colour (index = BLUE / PURP / PINK / BLACK)
extern const spram_sprite_t *const pending[4];   // grey border: entered, not scored yet
extern const spram_sprite_t *const green[4];     // right colour, right place
extern const spram_sprite_t *const yellow[4];    // right colour, wrong place
extern const spram_sprite_t *const red[4];       // colour not used

void showSprite(int id, int on);                                         // one sprite on/off
void hideAllSprites(void);                                               // everything off
void placeSprite(int id, uint8_t x, uint16_t y, const spram_sprite_t *s); // draw s for sprite id at (x, y)
void placeSpriteScaled(int id, uint8_t x, uint16_t y, uint8_t scale, const spram_sprite_t *s);
void showNumberAt(int first_id, uint8_t x, uint16_t y, float v, int *shown); // "d.dd" anywhere
void showNumber(int first_id, uint16_t y, float v, int *shown);           // speed as "d.dd"

// ---------------- Inputs ----------------

void inputPullup(int pin);      // input with internal pull-up (reads 1 unless pulled to GND)
void initButtons(void);         // 4 colour buttons + 1 ms debounce tick
int  waitButton(void);          // wait for one debounced press, returns BLUE ... BLACK

// ---------------- Puzzle 1 ----------------

void makeSecret(int secret[4]);                                           // random colour order
void score(const int secret[4], const int guess[4], int result[4]);      // 2 = green, 1 = yellow, 0 = red

// ---------------- Losing ----------------

void lose(void);                // fire the solenoid and stop

#endif
