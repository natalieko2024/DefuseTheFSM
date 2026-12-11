// goertzel.h
// Natalie Ko
// nko@g.hmc.edu
// 2 Dec 2026
// Goertzel algorithm header

#ifndef GOERTZEL_H
#define GOERTZEL_H

#include <stdint.h>

#define GZ_MAX_TONES 8

typedef struct {
    int          n_tones;               // number of target frequencies
    int          N;                     // samples per block
    int          idx;                   // samples processed in the current block
    const float *win;                   // Hamming window, N entries
    float        coeff[GZ_MAX_TONES];   // 2*cos(2*pi*f/Fs) per tone
    float        s1[GZ_MAX_TONES];      // Goertzel state
    float        s2[GZ_MAX_TONES];
    float        energy;                // sum of windowed x^2 in the current block

    // Results of the last finished block
    float        level[GZ_MAX_TONES];   // normalized level per tone (see top of file)
    float        block_energy;          // windowed energy of that block (silence check)
} goertzel_t;

// set up the Goertzel detector for target frequencies at sample rate fs, with N samples per block
void gz_init(goertzel_t *g, const float *freqs, int n_tones, float fs, int N, float *win_buf);

// Process len samples, returns 1 if a block finished (g->level / g->block_energy are valid and nonzero) during this call
int gz_process(goertzel_t *g, const int16_t *x, int len);

#endif
