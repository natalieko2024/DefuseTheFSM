// spriteload.h
// Load a binary sprite file (.BIN) from the SD card into RAM.
// The file holds only the image; the MCU decides where it goes on screen and passes
// that position to sendData() from sprite.c.
//
// File layout (made in a hex editor). Header numbers are 16-bit, big-endian
// (high byte first), so 64 is typed as "00 40" and 5120 as "14 00":
//
//   offset  size    field
//   0       2       width   pixels per row
//   2       2       count   total number of pixels (rows = count / width), max 65535
//   4       count   pixels  1 byte each (palette index), row by row from the
//                           top-left; 0xFF = transparent
//
// Example: TEST.BIN, 64 wide, 5120 pixels starts with
//   00 40  14 00
// and is 4 + 5120 = 5124 bytes long.

#ifndef SPRITELOAD_H
#define SPRITELOAD_H

#include <stdint.h>

#define SPR_TRANSPARENT 0xFF

typedef struct {
    uint16_t width;         // pixels per row
    uint16_t count;         // total pixels (rows = count / width)
} sprite_t;

// Open path (8.3 name, e.g. "TEST.BIN"), read the header into *spr and the pixels into
// buf (max = size of buf). Returns 1 on success, 0 if the file is missing, the header is
// incomplete, width is 0, count isn't a multiple of width, the sprite is bigger than buf,
// or the file size doesn't match the header.
int sprite_load(const char *path, sprite_t *spr, uint8_t *buf, uint32_t max);

#endif
