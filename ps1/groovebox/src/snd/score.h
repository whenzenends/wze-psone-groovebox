/* Score player (0.6): plays a note list (data/intro_score.h) through the generated
 * waveforms, with software pitch ramps and volume envelopes at 1 kHz, and echo copies
 * done as quieter repeated notes. Used for the WZE intro sound. */
#pragma once

void score_start(void);        /* starts the intro score now (runs in the 1 ms timer interrupt) */
void score_stop(void);         /* silences it and gives the voices back */
int  score_active_notes(void);
