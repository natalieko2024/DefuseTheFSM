// mic.h
// Natalie Ko
// nko@g.hmc.edu
// 2 Dec 2026
// Header for microphone functions

#ifndef MIC_H
#define MIC_H

#include "goertzel.h"

#define MIC_FS       15625.0f   // PCM sample rate (Hz)
#define MIC_GZ_N     512        // Goertzel block: 512 / 15625 = 32.8 ms, ~30.5 Hz resolution

// Start the microphone and the detector for target frequencies
void mic_init(const float *freqs, int n_tones);

// If a new Goertzel block finished since the last call, copy normalized tone level and total block energy, return 1
// If block not finished, return 0, keep previous outputs
int mic_read(float *levels, float *energy);

#endif
