// sd.h
// Minimal SD card driver (SPI mode) for STM32L432KC, sharing SPI1 with the FPGA.

#ifndef SD_H
#define SD_H

#include <stdint.h>

// SD card chip select: any free GPIO wired to the adaptor's "pin 4" pad (SD CS).
// Change this to the pin you actually use.
#ifndef SD_CE_PIN
#define SD_CE_PIN PB1
#endif

// SPI1 baud-rate dividers (SCK = PCLK / 2^(BR+1)), assuming the default 4 MHz MSI clock:
//   SD init must run at 100-400 kHz; afterwards the bus runs as fast as possible.
//   The fast rate is shared with the FPGA, so keep it <= ~12 MHz (FPGA oversampling limit).
//     4 MHz sysclk : SLOW 0b011 (250 kHz), FAST 0b000 (2 MHz, the fastest this clock allows)
//     80 MHz sysclk: SLOW 0b111 (312 kHz), FAST 0b010 (10 MHz)
#define SD_BR_SLOW 0b111
#define SD_BR_FAST 0b011  //100      // 80 MHz / 32 = 2.5 MHz (was 0b011 = 5 MHz) <- DEBUGGING FPGA MISSING CLOCK EDGES

// Change the SPI1 baud rate (initSPI ORs the BR bits, so calling it twice doesn't work).
void spiSetBaud(int br);

// Initialize the card. Returns 0 on success, negative on failure.
int sd_init(void);

// Read one 512-byte block (sector) into buf. Returns 0 on success, negative on failure.
int sd_read_block(uint32_t block, uint8_t *buf);

#endif