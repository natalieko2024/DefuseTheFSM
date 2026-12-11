// sprites_data.h
// Sprite pixel data stored in flash (see sprites_data.c).

#ifndef SPRITES_DATA_H
#define SPRITES_DATA_H

#include <stdint.h>

typedef struct {
    uint8_t        width;   // pixels per row (even)
    uint16_t       count;   // total pixels (rows = count / width)
    const uint8_t *px;      // pixel data, row by row
} sprite_rom_t;

extern const sprite_rom_t SPR_DECODE;
extern const sprite_rom_t SPR_SLOT;
extern const sprite_rom_t SPR_WRBLUE;
extern const sprite_rom_t SPR_WRPINK;
extern const sprite_rom_t SPR_WRPURP;
extern const sprite_rom_t SPR_WRBLACK;
extern const sprite_rom_t SPR_GDBLUE;
extern const sprite_rom_t SPR_GDPINK;
extern const sprite_rom_t SPR_GDPURP;
extern const sprite_rom_t SPR_GDBLACK;
extern const sprite_rom_t SPR_MISBLUE;
extern const sprite_rom_t SPR_MISPINK;
extern const sprite_rom_t SPR_MISPURP;
extern const sprite_rom_t SPR_MISBLACK;
extern const sprite_rom_t SPR_PNBLUE;
extern const sprite_rom_t SPR_PNPURP;
extern const sprite_rom_t SPR_PNPINK;
extern const sprite_rom_t SPR_PNBLACK;
extern const sprite_rom_t SPR_START;
extern const sprite_rom_t SPR_REDWIRE;
extern const sprite_rom_t SPR_1DONE;
extern const sprite_rom_t SPR_2DONE;
extern const sprite_rom_t SPR_3DONE;
extern const sprite_rom_t SPR_4DONE;
extern const sprite_rom_t SPR_STG1;
extern const sprite_rom_t SPR_STG2;
extern const sprite_rom_t SPR_STG3;
extern const sprite_rom_t SPR_STG4;
extern const sprite_rom_t SPR_SLOW;
extern const sprite_rom_t SPR_FAST;
extern const sprite_rom_t SPR_HOLDIT;
extern const sprite_rom_t SPR_DIG0;
extern const sprite_rom_t SPR_DIG1;
extern const sprite_rom_t SPR_DIG2;
extern const sprite_rom_t SPR_DIG3;
extern const sprite_rom_t SPR_DIG4;
extern const sprite_rom_t SPR_DIG5;
extern const sprite_rom_t SPR_DIG6;
extern const sprite_rom_t SPR_DIG7;
extern const sprite_rom_t SPR_DIG8;
extern const sprite_rom_t SPR_DIG9;
extern const sprite_rom_t SPR_DOT;
extern const sprite_rom_t SPR_NOW;
extern const sprite_rom_t SPR_GOAL;
extern const sprite_rom_t SPR_WIN;
extern const sprite_rom_t SPR_LOST;

#endif
