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

static uint8_t  sprite_buf[1024];   // moved from main.c
static sprite_t spr;                // moved from main.c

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