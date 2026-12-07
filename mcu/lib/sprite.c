// sprite.c
// Natalie Ko
// nko@g.hmc.edu
// 17 Nov 2026
// Source code for sprite functions

#include "STM32L432KC_SPI.h"
#include "STM32L432KC_TIM.h"
#include "main.h"
#include "sprite.h"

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

void sendEBRData(uint8_t x, uint8_t y, int n, uint8_t width, uint8_t spram_sel, uint16_t spram_addr, uint8_t ebr_addr, uint8_t data) {
    digitalWrite(FPGA_CE_PIN, 0);                 // start
    sendMemAdr(0b0, 0b0, 0b0, data);
    spiSendReceive(ebr_addr);
    spiSendReceive(0b0000000);
    spiSendReceive(y);
    spiSendReceive(0b0000000);
    spiSendReceive((uint8_t)(n / width));
    spiSendReceive(width);
    spiSendReceive(x);
    spiSendReceive((uint8_t)(((spram_sel & 0x3) << 6) | ((spram_addr >> 8) & 0x3F)));  // sel[1:0], addr[13:8]
    spiSendReceive((uint8_t)(spram_addr & 0xFF));                                       // addr[7:0]
    digitalWrite(FPGA_CE_PIN, 1);                 // end
}

void updateEBRHeader(uint8_t data, uint8_t ebr_addr, uint16_t header_data) {
    digitalWrite(FPGA_CE_PIN, 0);                 // start
    sendMemAdr(0b0, 0b0, 0b0, data);
    spiSendReceive(ebr_addr);
    spiSendReceive((uint8_t)(header_data >> 8));     // bits 15:8
    spiSendReceive((uint8_t)(header_data & 0xFF));   // bits 7:0
    digitalWrite(FPGA_CE_PIN, 1);                 // end
}