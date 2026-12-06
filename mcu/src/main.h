// main.h
// Natalie Ko
// nko@g.hmc.edu
// 15 Nov 2026
// Main header: general defines and selected portions of CMSIS files

#ifndef MAIN_H
#define MAIN_H

#include "STM32L432KC.h"

// SPI pins
#define MOSI_PIN PB5
#define MISO_PIN PB4
#define SCK_PIN PA5
#define CE_PIN PB0
#define REGDATA_PIN PA12//PA8

// reset display pin
# define LCD_RST PA11

# define FPGA_CE_PIN PB6

# define SOLENOID_PIN PA0

#define BUFF_LEN 32

#define SPEED_TOL     0.5f                   // within ±15% of the target counts as "at speed"
#define HOLD_MS       3000                    // whistle + speed must be held this long
#define BLOCK_MS      32.8f                   // one mic block
#define HOLD_COUNT    ((int)(HOLD_MS / BLOCK_MS))   // about 91 blocks
#define WRONG_MS      7000                           // wrong whistle/speed allowed this long
#define WRONG_BLOCKS  ((int)(WRONG_MS / BLOCK_MS))   // about 30 blocks
#define IDLE_BLOCKS   10                             // ~0.33 s of doing nothing resets the stage
#define SPIN_MIN      0.1f                           // rev/s: slower than this counts as "not spinning"
#define REST_MS      1000                          // must stop for this long between stages
#define REST_BLOCKS  ((int)(REST_MS / BLOCK_MS))   // about 30 blocks

#define MIN_ENERGY     3e7f   // below this: treat as silence (set from real readings)
#define DOMINANCE      3.0f   // best tone must be at least 4x the second-best
#define HOLD_BLOCKS    3      // same winner for ~100 ms

#endif // MAIN_H