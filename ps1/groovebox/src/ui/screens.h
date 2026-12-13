/* WZE Groovebox 1.0 screens: HOME + the WZE-50 Studio sections (SOUNDS, FX, SEQ, DRUM,
 * SETTINGS), on the TV, driven by the pad and by the keyboard's SHIFT shortcuts. */
#pragma once
#include <stdint.h>
#include "io/input.h"

void screens_init(void);
void screens_pad(const Input *in);            /* pad, once per frame */
void screens_shortcut(int key, int down);     /* keyboard: SHIFT + key (MIDI channel 16, note = key 0..31) */
void screens_shift(int held);                 /* keyboard: SHIFT pressed / let go (channel 16, CC 1) */
int  screens_drum_view(void);                 /* plain keys play the drums here (stage 2) */
void screens_draw(void);
uint32_t screens_drum_edit_ms(void);          /* when a drum's sound was last edited (render after a pause) */
void screens_say(const char *s);             /* a pop-up message in the header */
