// sprite.c
// Natalie Ko
// nko@g.hmc.edu
// 17 Nov 2026
// Source code for sprite functions

#include "STM32L432KC_SPI.h"
#include "STM32L432KC_TIM.h"
#include "main.h"
#include "sprite.h"
#include "spriteload.h"
#include "sprites_data.h"

static uint8_t  sprite_buf[1024];   // moved from main.c
static sprite_t spr;                // moved from main.c

spram_sprite_t slot, decode, wrblue, wrpink, wrpurp, wrblack, gdblue, gdpink, gdpurp, gdblack, misblue, mispink, mispurp, misblack, pnblue, pnpurp, pnpink, pnblack, start, slow, fast, holdit, onedone, twodone, threedone, fourdone, stg1, stg2, stg3, stg4, redwire;
spram_sprite_t digit[10], dot, lblnow, lblgoal;     // speed readout (puzzle 2)

// x, y is position data
// pix is pixel data
// n is pixel data size
void sendSprite(const uint8_t *pix, int n) {
    for (int i = 0; i < n; i++) spiSendReceive(pix[i]);
}

void sendMemAdr(uint8_t read, uint8_t mem, uint8_t type, uint8_t data) {
    uint8_t packet = ((read & 0x01) << 7) | ((mem  & 0x01) << 6) | ((type & 0x01) << 5) | (data  & 0x1F);
    spiSendReceive(packet);
}

void sendData(const uint8_t *pix, int n, uint8_t read, uint8_t mem, uint8_t type, uint8_t data, uint16_t spram_addr) {
    digitalWrite(FPGA_CE_PIN, 0);
    sendMemAdr(read, mem, type, data);
    if (mem == 0 && type == 1) {                                  // SPRAM: 14-bit word address
        spiSendReceive((uint8_t)((spram_addr >> 8) & 0x3F));      // addr[13:8]
        spiSendReceive((uint8_t)(spram_addr & 0xFF));             // addr[7:0]
    }
    sendSprite(pix, n);
    digitalWrite(FPGA_CE_PIN, 1);
}

void sendBackgroundFill(uint8_t color) {
    digitalWrite(FPGA_CE_PIN, 0);
    sendMemAdr(0b0, 0b0, 0b1, 0b0);      // memory, SPRAM, block 0
    spiSendReceive(0x00);                // addr[13:8]
    spiSendReceive(0x00);                // addr[7:0]
    for (int row = 0; row < 160; row++) {
        for (int i = 0; i < 120; i++) spiSendReceive(color);  // 60 visible words
        for (int i = 0; i < 8;   i++) spiSendReceive(0x00);   // 4 pad words
    }
    digitalWrite(FPGA_CE_PIN, 1);
}

void sendEBRData(uint8_t x, uint16_t y, uint8_t scale, uint16_t height, uint8_t width,
                 uint8_t spram_sel, uint16_t spram_addr, uint8_t ebr_addr, uint8_t data) {
    digitalWrite(FPGA_CE_PIN, 0);
    sendMemAdr(0b0, 0b0, 0b0, data);                                         // EBR block number
    spiSendReceive(ebr_addr);
    spiSendReceive((uint8_t)((y >> 8) & 0x01));                              // w0: y[8]
    spiSendReceive((uint8_t)(y & 0xFF));                                     //     y[7:0]
    spiSendReceive((uint8_t)(((scale & 0x7) << 5) | ((height >> 8) & 0x01)));// w1: scale, h[8]
    spiSendReceive((uint8_t)(height & 0xFF));                                //     h[7:0]
    spiSendReceive(width);                                                   // w2: width
    spiSendReceive(x);                                                       //     x
    spiSendReceive((uint8_t)(((spram_sel & 0x3) << 6) | ((spram_addr >> 8) & 0x3F))); // w3
    spiSendReceive((uint8_t)(spram_addr & 0xFF));
    digitalWrite(FPGA_CE_PIN, 1);
}

void updateEBRHeader(uint8_t data, uint8_t ebr_addr, uint16_t header_data) {
    digitalWrite(FPGA_CE_PIN, 0);                 // start
    sendMemAdr(0b0, 0b0, 0b0, data);
    spiSendReceive(ebr_addr);
    spiSendReceive((uint8_t)(header_data >> 8));     // bits 15:8
    spiSendReceive((uint8_t)(header_data & 0xFF));   // bits 7:0
    digitalWrite(FPGA_CE_PIN, 1);                 // end
}

#define SPRAM_WORDS 16384u          // 16K x 16 per SPRAM block
#define BG_WORDS    10240u          // background: 160 rows x 64 words in block 0

static uint8_t  next_block = 0;          // next free SPRAM location
static uint16_t next_addr  = BG_WORDS;   // 10240: right after the background

void spramStart(uint8_t block, uint16_t addr) {
    next_block = block;
    next_addr  = addr;
}

// Load a sprite from the SD card into the next free SPRAM space.
// Fills *s with where it went and its size. Returns 1 on success, 0 on error / SPRAM full.
int loadSprite(const char *path, spram_sprite_t *s) {
    if (!sprite_load(path, &spr, sprite_buf, sizeof sprite_buf)) return 0;

    uint16_t words = spr.count / 2;                     // 2 pixels per word
    if ((uint32_t)next_addr + words > SPRAM_WORDS) {    // doesn't fit: go to the next block
        next_block++;
        next_addr = 0;
    }
    if (next_block > 3) return 0;                       // all 4 blocks full

    sendData(sprite_buf, spr.count, 0b0, 0b0, 0b1, next_block, next_addr);

    s->block  = next_block;
    s->addr   = next_addr;
    s->width  = (uint8_t)spr.width;
    s->height = spr.count / spr.width;
    next_addr += words;
    return 1;
}

// Copy a sprite stored in flash (sprites_data.c) into the next free SPRAM space.
// Same as loadSprite, but without the SD card. Returns 1 on success, 0 if SPRAM is full.
int loadSpriteRom(const sprite_rom_t *r, spram_sprite_t *s) {
    uint16_t words = r->count / 2;                      // 2 pixels per word
    if ((uint32_t)next_addr + words > SPRAM_WORDS) {    // doesn't fit: go to the next block
        next_block++;
        next_addr = 0;
    }
    if (next_block > 3) return 0;                       // all 4 blocks full

    sendData(r->px, r->count, 0b0, 0b0, 0b1, next_block, next_addr);

    s->block  = next_block;
    s->addr   = next_addr;
    s->width  = r->width;
    s->height = r->count / r->width;
    next_addr += words;
    return 1;
}

// ---------------- Screen layout (all in EBR block 0) ----------------
//   sprite 0       0x04          DECODE title
//   sprites 1-20   0x08 - 0x54   board: 5 rows x 4 columns, one entry per position
//   sprites 21-33  0x58 - 0x88   messages

// Show image s at board position (r, c): r = row 0-4, c = column 0-3
void setSlot(int r, int c, const spram_sprite_t *s) {
    uint8_t ebr_addr = 0x08 + 4 * (r * 4 + c);
    sendEBRData(16 + 56 * c, 40 + 56 * r, 2, s->height, s->width, s->block, s->addr, ebr_addr, 0b0);
}

// Copy every image from flash (sprites_data.c) into SPRAM and set up all EBR entries.
// Call once at startup, after sendBackgroundFill.
// Leaves the title and an empty board (all SLOT) showing, messages off.
void initSprites(void) {

    loadSpriteRom(&SPR_DECODE,   &decode);
    loadSpriteRom(&SPR_SLOT,     &slot);
    loadSpriteRom(&SPR_WRBLUE,   &wrblue);
    loadSpriteRom(&SPR_WRPINK,   &wrpink);
    loadSpriteRom(&SPR_WRPURP,   &wrpurp);
    loadSpriteRom(&SPR_WRBLACK,  &wrblack);
    loadSpriteRom(&SPR_GDBLUE,   &gdblue);
    loadSpriteRom(&SPR_GDPINK,   &gdpink);
    loadSpriteRom(&SPR_GDPURP,   &gdpurp);
    loadSpriteRom(&SPR_GDBLACK,  &gdblack);
    loadSpriteRom(&SPR_MISBLUE,  &misblue);
    loadSpriteRom(&SPR_MISPINK,  &mispink);
    loadSpriteRom(&SPR_MISPURP,  &mispurp);
    loadSpriteRom(&SPR_MISBLACK, &misblack);
    loadSpriteRom(&SPR_PNBLUE,   &pnblue);     // grey border + colour: entered, not yet scored
    loadSpriteRom(&SPR_PNPURP,   &pnpurp);
    loadSpriteRom(&SPR_PNPINK,   &pnpink);
    loadSpriteRom(&SPR_PNBLACK,  &pnblack);
    loadSpriteRom(&SPR_START,    &start);
    loadSpriteRom(&SPR_REDWIRE,  &redwire);
    loadSpriteRom(&SPR_1DONE,    &onedone);
    loadSpriteRom(&SPR_2DONE,    &twodone);
    loadSpriteRom(&SPR_3DONE,    &threedone);
    loadSpriteRom(&SPR_4DONE,    &fourdone);
    loadSpriteRom(&SPR_STG1,     &stg1);
    loadSpriteRom(&SPR_STG2,     &stg2);
    loadSpriteRom(&SPR_STG3,     &stg3);
    loadSpriteRom(&SPR_STG4,     &stg4);
    loadSpriteRom(&SPR_SLOW,     &slow);
    loadSpriteRom(&SPR_FAST,     &fast);
    loadSpriteRom(&SPR_HOLDIT,   &holdit);

    // speed readout: digits 0-9, decimal point, labels
    const sprite_rom_t *dig_rom[10] = { &SPR_DIG0, &SPR_DIG1, &SPR_DIG2, &SPR_DIG3, &SPR_DIG4,
                                        &SPR_DIG5, &SPR_DIG6, &SPR_DIG7, &SPR_DIG8, &SPR_DIG9 };
    for (int i = 0; i < 10; i++) loadSpriteRom(dig_rom[i], &digit[i]);
    loadSpriteRom(&SPR_DOT,      &dot);
    loadSpriteRom(&SPR_NOW,      &lblnow);
    loadSpriteRom(&SPR_GOAL,     &lblgoal);

    // title (sprite 0)
    sendEBRData(16, 4, 2, decode.height, decode.width, decode.block, decode.addr, 0x04, 0b0);

    // board (sprites 1-20): every position starts as an empty SLOT
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 4; c++)
            setSlot(r, c, &slot);

    // messages (sprites 21-33): centred
    sendEBRData(12,  138, 2, start.height,     start.width,     start.block,     start.addr,     0x58, 0b0);  // START     sprite 21
    sendEBRData(8,   138, 2, redwire.height,   redwire.width,   redwire.block,   redwire.addr,   0x5C, 0b0);  // REDWIRE   sprite 22
    sendEBRData(36,  150, 2, onedone.height,   onedone.width,   onedone.block,   onedone.addr,   0x60, 0b0);  // 1DONE     sprite 23
    sendEBRData(32,  150, 2, twodone.height,   twodone.width,   twodone.block,   twodone.addr,   0x64, 0b0);  // 2DONE     sprite 24
    sendEBRData(32,  150, 2, threedone.height, threedone.width, threedone.block, threedone.addr, 0x68, 0b0);  // 3DONE     sprite 25
    sendEBRData(32,  150, 2, fourdone.height,  fourdone.width,  fourdone.block,  fourdone.addr,  0x6C, 0b0);  // 4DONE     sprite 26
    sendEBRData(74,  120, 2, stg1.height,      stg1.width,      stg1.block,      stg1.addr,      0x70, 0b0);  // STG1      sprite 27
    sendEBRData(70,  120, 2, stg2.height,      stg2.width,      stg2.block,      stg2.addr,      0x74, 0b0);  // STG2      sprite 28
    sendEBRData(70,  120, 2, stg3.height,      stg3.width,      stg3.block,      stg3.addr,      0x78, 0b0);  // STG3      sprite 29
    sendEBRData(70,  120, 2, stg4.height,      stg4.width,      stg4.block,      stg4.addr,      0x7C, 0b0);  // STG4      sprite 30
    sendEBRData(54,  180, 2, slow.height,      slow.width,      slow.block,      slow.addr,      0x80, 0b0);  // SLOW      sprite 31
    sendEBRData(60,  180, 2, fast.height,      fast.width,      fast.block,      fast.addr,      0x84, 0b0);  // FAST      sprite 32
    sendEBRData(46,  180, 2, holdit.height,    holdit.width,    holdit.block,    holdit.addr,    0x88, 0b0);  // HOLDIT    sprite 33

    // header: title + board on, messages off
    // dummy = sprite 15 (entry 0x40): y = 511 (never drawn), width:x = header word 1
    sendEBRData(0x00, 511, 0, 0, 0x00, 0b0, 0, 0x40, 0b0);   // word 1 = 0x0000

    updateEBRHeader(0b0, 0x00, 0xF801);   // title + row 0 (0xF800) + dummy (0x0001)
    updateEBRHeader(0b0, 0x01, 0x0000);   // keep real words 1-3 at 0 (word 2 reads real word 1, etc.)
    updateEBRHeader(0b0, 0x02, 0x0000);
    updateEBRHeader(0b0, 0x03, 0x0000);
}
