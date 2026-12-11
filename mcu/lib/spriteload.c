// spriteload.c
// Load a binary sprite file (.BIN) from the SD card into RAM.
// See spriteload.h for the file format.

#include "ff.h"
#include "spriteload.h"

static uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }

int sprite_load(const char *path, sprite_t *spr, uint8_t *buf, uint32_t max) {
    static FIL file;                                  // static: FIL is ~550 bytes, too big for a small stack
    uint8_t h[4];
    UINT br;
    int ok = 0;

    if (f_open(&file, path, FA_READ) != FR_OK) return 0;

    if (f_read(&file, h, sizeof h, &br) == FR_OK && br == sizeof h) {
        spr->width  = be16(&h[0]);
        spr->count  = be16(&h[2]);

        if (spr->width > 0 && spr->count > 0 && spr->count % spr->width == 0 &&
            spr->count <= max &&
            f_size(&file) == sizeof h + spr->count &&                     // header matches file
            f_read(&file, buf, (UINT)spr->count, &br) == FR_OK && br == spr->count)
            ok = 1;
    }

    f_close(&file);
    return ok;
}
