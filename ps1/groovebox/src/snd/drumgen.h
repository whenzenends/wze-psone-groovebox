/* Drum sound generator (see drumgen.c): the Studio's 8 drums as whole-number maths. */
#pragma once
#include <stdint.h>

#define DRUMGEN_SR 22050

typedef struct {
	uint8_t chip;                      /* 0 = analog engine, 1 = 8-bit */
	int8_t  oct;                       /* -1 / 0 / +1 */
	uint8_t tune, decay, tone;         /* 0..100, 50 = as designed */
} DrumParams;

/* render drum d (0 KICK .. 7 COW) into out (normalised); work = scratch of max_n words.
 * Returns the length; *peak = loudness before normalising (Q15, 32768 = full scale). */
int drumgen_render(int d, const DrumParams *p, int16_t *out, int32_t *work, int max_n, int *peak);
/* encode to SPU ADPCM (one-shot, ends silent); returns the bytes written (n/28 + 1 blocks) */
int drumgen_adpcm(const int16_t *pcm, int n, uint8_t *out);
/* the same in slices, for the main loop */
void drumgen_begin(int d, const DrumParams *p, int16_t *out, int32_t *work, int max_n);
int  drumgen_step(int samples);        /* 1 = done (out is normalised) */
int  drumgen_length(void);
int  drumgen_peak(void);
void drumgen_adpcm_begin(const int16_t *pcm, int n, uint8_t *out);
int  drumgen_adpcm_step(int blocks);   /* bytes when done, else 0 */
