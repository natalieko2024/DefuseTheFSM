// sd.c
// Minimal SD card driver (SPI mode) for STM32L432KC.
// Supports SDSC (v1/v2) and SDHC/SDXC cards. Read-only: init + single-block read.
//
// Requires initSPI() to have been called first (mode 0, 8-bit, MSB first),
// and every other SPI device's CS (e.g. the FPGA's) held high while the card is in use.

#include "sd.h"
#include "STM32L432KC.h"
#include <stdio.h>

#define SD_CS_LOW()   digitalWrite(SD_CE_PIN, 0)
#define SD_CS_HIGH()  digitalWrite(SD_CE_PIN, 1)

static uint8_t sd_block_addressing;   // 1 = SDHC/SDXC (address in blocks), 0 = SDSC (address in bytes)

void spiSetBaud(int br) {
    while (SPI1->SR & SPI_SR_BSY);                          // finish any transfer in progress
    SPI1->CR1 &= ~SPI_CR1_SPE;                              // BR may only change while SPI is disabled
    SPI1->CR1 = (SPI1->CR1 & ~SPI_CR1_BR) | _VAL2FLD(SPI_CR1_BR, br);
    SPI1->CR1 |= SPI_CR1_SPE;
}

// Wait for an R1 response: the card answers within 8 bytes with a byte whose MSB is 0.
static uint8_t sd_wait_r1(void) {
    for (int i = 0; i < 10; i++) {
        uint8_t r = spiSendReceive(0xFF);
        if (!(r & 0x80)) return r;
    }
    return 0xFF;                                            // no response
}

// Send a 6-byte command frame and return its R1 response. CS must already be low.
// CRC only matters for CMD0 and CMD8 (SPI mode ignores it afterwards), but the end bit must be 1.
static uint8_t sd_cmd(uint8_t cmd, uint32_t arg, uint8_t crc) {
    spiSendReceive(0xFF);                                   // one idle byte before each command
    spiSendReceive(0x40 | cmd);                             // start bit 0, transmission bit 1, 6-bit index
    spiSendReceive((uint8_t)(arg >> 24));
    spiSendReceive((uint8_t)(arg >> 16));
    spiSendReceive((uint8_t)(arg >> 8));
    spiSendReceive((uint8_t)(arg));
    spiSendReceive(crc);
    return sd_wait_r1();
}

static void sd_deselect(void) {
    SD_CS_HIGH();
    spiSendReceive(0xFF);                                   // extra clocks so the card releases MISO
}

int sd_init(void) {
    uint8_t r, resp[4];
    int v2 = 0;

    pinMode(SD_CE_PIN, GPIO_OUTPUT);
    SD_CS_HIGH();

    // Pull-up on MISO (PB4): the card's DO is open until it is initialized
    GPIOB->PUPDR = (GPIOB->PUPDR & ~GPIO_PUPDR_PUPD4) | (1u << GPIO_PUPDR_PUPD4_Pos);

    spiSetBaud(SD_BR_SLOW);                                 // 100-400 kHz for initialization

    // >= 74 clocks with CS high (and MOSI high) to put the card into SPI-ready state
    for (int i = 0; i < 10; i++) spiSendReceive(0xFF);

    SD_CS_LOW();

    // CMD0: GO_IDLE_STATE -> expect 0x01 (idle)
    if (sd_cmd(0, 0, 0x95) != 0x01) { sd_deselect(); return -1; }

    // CMD8: SEND_IF_COND (2.7-3.6 V, check pattern 0xAA). v1 cards reject it as illegal.
    r = sd_cmd(8, 0x000001AA, 0x87);
    if (r == 0x01) {
        for (int i = 0; i < 4; i++) resp[i] = spiSendReceive(0xFF);   // R7 trailing bytes
        if (resp[2] != 0x01 || resp[3] != 0xAA) { sd_deselect(); return -2; }  // voltage not accepted
        v2 = 1;
    }

    r = sd_cmd(8, 0x000001AA, 0x87);
    if (r == 0x01) {
        for (int i = 0; i < 4; i++) resp[i] = spiSendReceive(0xFF);   // R7 trailing bytes
        if (resp[2] != 0x01 || resp[3] != 0xAA) { sd_deselect(); return -2; }  // voltage not accepted
        v2 = 1;
    }

    printf("CMD8 r=%02X v2=%d\n", r, v2);

    // ACMD41 (CMD55 then CMD41) until the card leaves idle state. Can take up to ~1 s.
    uint8_t r55;
    for (int tries = 0; ; tries++) {
        r55 = sd_cmd(55, 0, 0x01);
        r   = sd_cmd(41, v2 ? 0x40000000 : 0, 0x01);          // HCS bit set for v2 cards
        if (tries < 5 || tries % 2000 == 0)
            printf("try %d: CMD55=%02X CMD41=%02X\n", tries, r55, r);
        if (r == 0x00) break;
        if (tries > 20000) { sd_deselect(); return -3; }    // ~8 s max; most cards finish in 1-2 s
    }

    if (v2) {
        // CMD58: READ_OCR. CCS bit (bit 30) = 1 means SDHC/SDXC (block addressing)
        if (sd_cmd(58, 0, 0x01) != 0x00) { sd_deselect(); return -4; }
        for (int i = 0; i < 4; i++) resp[i] = spiSendReceive(0xFF);
        sd_block_addressing = (resp[0] & 0x40) ? 1 : 0;
    } else {
        sd_block_addressing = 0;
    }

    if (!sd_block_addressing) {
        // CMD16: SET_BLOCKLEN = 512 for byte-addressed cards
        if (sd_cmd(16, 512, 0x01) != 0x00) { sd_deselect(); return -5; }
    }

    sd_deselect();
    spiSetBaud(SD_BR_FAST);                                 // full speed for the SD card and the FPGA
    return 0;
}

int sd_read_block(uint32_t block, uint8_t *buf) {
    uint32_t addr = sd_block_addressing ? block : block * 512u;
    uint8_t  t;

    SD_CS_LOW();

    // CMD17: READ_SINGLE_BLOCK
    if (sd_cmd(17, addr, 0x01) != 0x00) { sd_deselect(); return -1; }

    // Wait for the data start token 0xFE (card sends 0xFF while busy)
    for (int i = 0; ; i++) {
        t = spiSendReceive(0xFF);
        if (t != 0xFF) break;
        if (i > 100000) { sd_deselect(); return -2; }
    }
    if (t != 0xFE) { sd_deselect(); return -3; }            // error token

    for (int i = 0; i < 512; i++) buf[i] = spiSendReceive(0xFF);
    spiSendReceive(0xFF);                                   // 16-bit CRC (ignored)
    spiSendReceive(0xFF);

    sd_deselect();
    return 0;
}