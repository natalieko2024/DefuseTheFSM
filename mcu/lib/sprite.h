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
void sendEBRData(uint8_t x, uint8_t y, int n, uint8_t width, uint8_t spram_sel, uint16_t spram_addr, uint8_t ebr_addr, uint8_t data);
void updateEBRHeader(uint8_t data, uint8_t ebr_addr, uint16_t header_data);
#endif