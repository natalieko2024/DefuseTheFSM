// goertzel.c
// Natalie Ko
// nko@g.hmc.edu
// 2 Dec 2026
// Goertzel algorithm implementation, based on ST DT0089

#include <math.h>
#include "goertzel.h"

#define GZ_PI 3.14159265358979f

// set up detector before any audio arrives
void gz_init(goertzel_t *g, const float *freqs, int n_tones, float fs, int N, float *win_buf) {
    if (n_tones > GZ_MAX_TONES) n_tones = GZ_MAX_TONES; // safety check: max 8 tones to prevent overflow
    // store parameters
    g->n_tones = n_tones;
    g->N       = N;     // 512 samples per block
    g->idx     = 0;     // block starts empty
    g->win     = win_buf;
    g->energy  = 0.0f;  // nothing collected yet
    g->block_energy = 0.0f;

    // build hamming window table: 512 numbers that rise from 0.08 to 1.0 to 0.08
    // windowing (from E80!) -> prevent frequency signal from jumping at sampling edges and capturing "false freqs"
    // Hamming window instead of hanning (recommended by ST design)
    for (int n = 0; n < N; n++)
        win_buf[n] = 0.54f - 0.46f * cosf(2.0f * GZ_PI * (float)n / (float)(N - 1));

    // compute the Goertzel coefficients for each target frequency
    for (int t = 0; t < n_tones; t++) {
        g->coeff[t] = 2.0f * cosf(2.0f * GZ_PI * freqs[t] / fs);
        g->s1[t] = g->s2[t] = 0.0f;
        g->level[t] = 0.0f;
    }
}

// runs in the interrupt
// add 16 new samples to the 512 block, computes Goertzel state for each target freq
// return 1 if block finished (g->level and g->block_energy are valid) otherwise 0
int gz_process(goertzel_t *g, const int16_t *x, int len) {
    // initialize finished flag
    int finished = 0;

    // for each sample
    for (int i = 0; i < len; i++) {
        // apply the Hamming window value at that sample position
        float v = (float)x[i] * g->win[g->idx];
        // collect energy (signal strength thats why multiply) of all sound in the block
        g->energy += v * v;

        // Goertzel filter for each tone (formula from ST)
        // if input contains the swing frequency s1/s2 grown bigger than other frequencies, so the magnitude will be bigger
        for (int t = 0; t < g->n_tones; t++) {
            float s0 = v + g->coeff[t] * g->s1[t] - g->s2[t];
            g->s2[t] = g->s1[t];
            g->s1[t] = s0;
        }

        // increment sample index, check for block completion
        if (++g->idx == g->N) {                                   // block complete
            float norm = (g->energy > 0.0f) ? 2.0f / ((float)g->N * g->energy) : 0.0f;
            for (int t = 0; t < g->n_tones; t++) {
                float s1 = g->s1[t], s2 = g->s2[t];
                // see how strong each tone is, turn it into a fraction of total strength
                float mag2 = s1 * s1 + s2 * s2 - g->coeff[t] * s1 * s2;
                g->level[t] = mag2 * norm;
                g->s1[t] = g->s2[t] = 0.0f; // reset tone strength
            }
            g->block_energy = g->energy;    // save block energy
            g->energy = 0.0f;   // reset block energy
            g->idx = 0;
            finished = 1;
        }
    }
    return finished;
}
