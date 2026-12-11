// game.h
// Natalie Ko
// nko@g.hmc.edu
// 8 Dec 2026
// Game logic header

#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "sprite.h"

// colors
enum { BLUE, PURP, PINK, BLACK };

// Sprites on the screen

// Sprite numbers
#define ID_TITLE        0
#define ID_BOARD(r, c)  (1 + 4 * (r) + (c))   // r = row 0-4, c = column 0-3
#define ID_START        21
#define ID_END          21                    // win/lose message (reuses the unused START entry)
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

// Puzzle 2 screen layout (pixel positions)
#define COLOR_X         100                   // 40x40 colour square, centred
#define COLOR_Y         64
#define NUM_X           136                   // left edge of both speed numbers
#define NOW_Y           228
#define GOAL_Y          256

// Puzzle 1 slot borders
extern const spram_sprite_t *const pending[4];   // grey border: entered, not scored yet
extern const spram_sprite_t *const green[4];     // right colour, right place
extern const spram_sprite_t *const yellow[4];    // right colour, wrong place
extern const spram_sprite_t *const red[4];       // colour not used

// Turn a sprite on/off
void showSprite(int id, int on);        
// Turn all sprites off                                 
void hideAllSprites(void);      
// Draw sprite id at (x, y)
void placeSprite(int id, uint8_t x, uint16_t y, const spram_sprite_t *s); 
// Draw sprite but scaled at (x ,y)
void placeSpriteScaled(int id, uint8_t x, uint16_t y, uint8_t scale, const spram_sprite_t *s);  
// Draw sprite number, 2 d.p.
void showNumber(int first_id, uint8_t x, uint16_t y, float v, int *shown); 
void showEnd(const spram_sprite_t *s);                   // clear screen, show win/lose message

// Button debouncer and collecting inputs (based on Rai's lab 4)
// Configure internal pull-up
void inputPullup(int pin);
// Set up buttons and 1 ms debounce SYSTICK
void initButtons(void);
// wait for a debounced press and return color
int  waitButton(void);

// Make random color order
void makeSecret(int secret[4]);
// Keep track of user inputs and color correctness
void score(const int secret[4], const int guess[4], int result[4]);      // 2 = green, 1 = yellow, 0 = red

// Solenoid trigger (lose logic)
void lose(void); 

#endif
