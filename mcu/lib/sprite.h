// sprite.h
// Natalie Ko
// nko@g.hmc.edu
// 17 Nov 2026
// Header for sprite functions

#ifndef sprite_H
#define sprite_H

#include <stdint.h>

void sendSprite(const uint8_t *pix, int n);
void sendMemAdr(uint8_t read, uint8_t mem, uint8_t type, uint8_t data);
void sendData(const uint8_t *pix, int n, uint8_t read, uint8_t mem, uint8_t type, uint8_t data, uint16_t spram_addr);
void sendBackgroundFill(uint8_t color);
void sendEBRData(uint8_t x, uint16_t y, uint8_t scale, uint16_t height, uint8_t width, uint8_t spram_sel, uint16_t spram_addr, uint8_t ebr_addr, uint8_t data);
void updateEBRHeader(uint8_t data, uint8_t ebr_addr, uint16_t header_data);

typedef struct {
    uint8_t  block;     // SPRAM block
    uint16_t addr;      // SPRAM word address
    uint8_t  width;     // pixels per row
    uint16_t height;    // rows
} spram_sprite_t;

void spramStart(uint8_t block, uint16_t addr);
int  loadSprite(const char *path, spram_sprite_t *s);         // from the SD card

#include "sprites_data.h"
int  loadSpriteRom(const sprite_rom_t *r, spram_sprite_t *s);  // from flash (sprites_data.c)

void initSprites(void);                                    // load everything, show title + empty board
void setSlot(int r, int c, const spram_sprite_t *s);       // board position (row 0-4, col 0-3) shows image s

extern spram_sprite_t slot, decode, wrblue, wrpink, wrpurp, wrblack, gdblue, gdpink, gdpurp, gdblack, misblue, mispink, mispurp, misblack, pnblue, pnpurp, pnpink, pnblack, start, slow, fast, holdit, onedone, twodone, threedone, fourdone, stg1, stg2, stg3, stg4, redwire;
extern spram_sprite_t digit[10], dot, lblnow, lblgoal;   // speed readout (puzzle 2)
#endif