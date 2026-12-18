/* WZE Groovebox 1.0 MIDI map (SETTINGS > MIDI): which channel plays, which note is key 1, and
 * what works as SHIFT. The WZE-50's own SHIFT (channel 16 notes, CC 1) always works too.
 * LEARN: press the lowest key, then the key, pad or pedal to use as SHIFT. */
#pragma once
#include <stdint.h>
#include "io/input.h"

enum { SHIFT_WZE, SHIFT_NOTE, SHIFT_CC };
#define MIDI_CH_TRACKS 17       /* 1.2.1: channels 1-4 play DRUM, BASS, CHORDS, LEAD */
typedef struct {
	int ch;                 /* 0 = any channel (plays the selected track), 1..16, MIDI_CH_TRACKS */
	int base;               /* MIDI note played by key 1 (WZE-50: 53 = F3) */
	int shift_type, shift_num;
} MidiMap;
extern MidiMap midimap;
extern int midimap_learn;   /* 0 off, 1 waiting for the lowest key, 2 waiting for SHIFT */

void midimap_note(int on, int note, int vel, int ch);
void midimap_cc(int cc, int val, int ch);
void midimap_learn_start(void);
void midimap_learn_skip(void);   /* keep the WZE SHIFT */
void midimap_name_shift(char *s);

/* WZE-50 encoder (1.1): call once per frame after input_frame(); adds the queued turns and
 * clicks to this frame's pad state. */
void midimap_encoder_apply(Input *in);
extern int midimap_enc_mode;   /* -1 none yet, 0 = UP/DOWN, 1 = LEFT/RIGHT */
