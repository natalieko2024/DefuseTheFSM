// encoder.h
// Natalie Ko
// nko@g.hmc.edu
// 5 Dec 2026
// Header for quadrature motor encoder speed
// Taken from my Lab 5 code with some modifications to fit the project

#ifndef ENCODER_H
#define ENCODER_H

#define ENCODER_A_PIN  PA7      // check pins
#define ENCODER_B_PIN  PA9      // check pins
#define SPEED_TIM TIM15
#define ROTATION    408      // pulses per revolution

#define SPEED_WINDOW_TICKS 2500          // 250 ms at TIM15's 10 kHz tick

// Set up the encoder pins, interrupts, timers
void encoder_init(void);

// Returns speed in rev/s
int encoder_update(float *speed);        // 1 = new speed in *speed (rev/s), 0 = not yet

#endif
