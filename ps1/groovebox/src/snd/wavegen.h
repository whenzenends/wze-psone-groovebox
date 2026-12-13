/* Generated waveforms (0.6): built by code at start-up and placed in sound RAM.
 * Nothing is stored in the program: each wave is computed, encoded to SPU-ADPCM on the
 * PS1 and uploaded. Each wave exists twice:
 *   short loop: 28 samples  (one ADPCM block)  -> up to ~6.3 kHz, for high notes
 *   long  loop: 112 samples (four blocks)      -> cleaner, for notes up to ~1.6 kHz
 * plus a noise sample. */
#pragma once
#include <stdint.h>

enum {
	WAVE_SINE, WAVE_TRI, WAVE_SAW, WAVE_SQUARE, WAVE_PULSE25, WAVE_CHIME,   /* 0-7: also used by the intro score */
	WAVE_SAW_SOFT, WAVE_SQUARE_SOFT,
	WAVE_SAW_DARK, WAVE_SAW_MID, WAVE_SQR_DARK, WAVE_SQR_MID,                /* 0.6 stage 3: shades for TONE */
	WAVE_PULSE_DARK, WAVE_PULSE_MID,
	WAVE_PULSE12, WAVE_NESTRI,                                               /* 1.0: 8-BIT engine */
	NUM_WAVES
};

/* TONE (0 dark .. 3 bright): the shade of `wave` to use. The PS1 has no filter, so
 * darker = the same wave built from fewer harmonics. */
int wavegen_tone(int wave, int tone);

void     wavegen_init(uint32_t spu_base);      /* build + upload everything from spu_base */
uint32_t wavegen_end(void);                    /* first free SPU address after the waves */

/* SPU address and pitch register for `wave` at frequency hz_x8 (Hz x 8).
 * Picks the long loop when the pitch allows it, else the short loop. */
uint32_t wavegen_addr(int wave, uint32_t hz_x8, uint16_t *pitch_reg);
uint32_t wavegen_noise_addr(void);             /* looped white-noise sample (44.1 kHz) */
int      wavegen_errors(void);                 /* blocks that read back wrong (AUTOTEST) */
