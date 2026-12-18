/* WZE Groovebox 1.0 MIDI map (see midimap.h) */
#include <stdio.h>
#include "io/midimap.h"
#include "seq/seq.h"
#include "snd/synth.h"
#include "fx/cloud.h"
#include "ui/screens.h"
#include <psxpad.h>

#define WZE_SHORTCUT_CH 15                    /* the WZE-50 sends SHIFT + key on channel 16 */

MidiMap midimap = { .ch = 0, .base = BASE_NOTE, .shift_type = SHIFT_WZE, .shift_num = 0 };
int midimap_learn = 0;
static int shift_held = 0;

static const char *const nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

void midimap_learn_start(void) { midimap_learn = 1; screens_say("PRESS YOUR LOWEST KEY"); }
void midimap_learn_skip(void) {
	if (midimap_learn == 2) { midimap.shift_type = SHIFT_WZE; screens_say("SHIFT: WZE-50 (CH 16)"); }
	midimap_learn = 0;
}
void midimap_name_shift(char *s) {
	if (midimap.shift_type == SHIFT_NOTE) sprintf(s, "%s%d", nn[midimap.shift_num % 12], midimap.shift_num / 12 - 1);
	else if (midimap.shift_type == SHIFT_CC) sprintf(s, "CC %d", midimap.shift_num);
	else sprintf(s, "WZE CH16");
}

void midimap_note(int on, int note, int vel, int ch) {
	/* channel 16 = the WZE-50's SHIFT + key, unless another SHIFT was learned (1.2.1) */
	if (ch == WZE_SHORTCUT_CH && midimap.shift_type == SHIFT_WZE && midimap.ch != 16) { screens_shortcut(note, on); return; }
	if (note == 255) { seq_panic(); synth_all_off(); return; }      /* all notes off */
	if (midimap_learn && on) {
		char s[32];
		if (midimap_learn == 1) {
			midimap.base = note; midimap_learn = 2;
			sprintf(s, "KEY 1 = %s%d. NOW SHIFT", nn[note % 12], note / 12 - 1); screens_say(s);
		} else {
			midimap.shift_type = SHIFT_NOTE; midimap.shift_num = note; midimap_learn = 0;
			midimap_name_shift(s + 16); sprintf(s, "SHIFT = %s", s + 16); screens_say(s);
		}
		return;
	}
	if (midimap_learn) return;
	int tr = cur_track;
	if (midimap.ch == MIDI_CH_TRACKS) { if (ch > 3) return; tr = ch; }   /* channels 1-4 = DRUM BASS CHORDS LEAD */
	else if (midimap.ch && ch != midimap.ch - 1) return;
	if (midimap.shift_type == SHIFT_NOTE && note == midimap.shift_num) { shift_held = on; screens_shift(on); return; }
	int key = note - midimap.base;
	if (shift_held) { screens_shortcut(key, on); return; }
	if (on) cloud_particle(note * 21, 3, 0xc8c8c8);
	seq_note(tr, note, key, on, vel);                    /* 1.2.1: every note plays and records, at its pitch */
}

/* ---- WZE-50 encoder, channel 16 (1.2.1 layout) ----
 *   CC 2 turn in UP/DOWN mode · CC 3 turn in LEFT/RIGHT mode · CC 6 SHIFT + turn = TRACK (L2/R2)
 *        value 65.. = up / right / next (one per click), ..63 = down / left / previous
 *   CC 4 mode shown on the keyboard: 0 = UP/DOWN, 127 = LEFT/RIGHT (sketch 1.2.1: SHIFT + click)
 *   CC 5 click held = HOME (127) · CC 7 click = X (127 down, 0 up; sketch 1.1 sent it on SHIFT + click)
 *   Pages: LEFT / RIGHT past the last value turn the page (screens.c), so no page control here.
 * Turns are queued and handed to the screens one step per frame, as pad presses. */
static int enc_v, enc_h, enc_p, enc_tri, enc_x_press, enc_x_release;
int midimap_enc_mode = -1;          /* -1 = no encoder seen yet, 0 = UP/DOWN, 1 = LEFT/RIGHT */

static int clamp8(int x) { return x < -8 ? -8 : x > 8 ? 8 : x; }

static int encoder_cc(int cc, int val) {
	int d = val >= 65 ? val - 64 : val <= 63 ? val - 64 : 0;
	switch (cc) {
	case 2: enc_v = clamp8(enc_v + d); break;
	case 3: enc_h = clamp8(enc_h + d); break;
	case 6: enc_p = clamp8(enc_p + d); break;
	case 4: midimap_enc_mode = val >= 64; return 1;
	case 5: if (val >= 64) enc_tri = 1; break;
	case 7: if (val >= 64) enc_x_press = 1; else enc_x_release = 1; break;   /* latched: a quick tap still counts */
	default: return 0;
	}
	if (midimap_enc_mode < 0) midimap_enc_mode = cc == 3;
	screens_shift_used();
	return 1;
}

void midimap_encoder_apply(Input *in) {
	uint16_t p = 0;
	if (enc_v > 0) { p |= PAD_UP; enc_v--; } else if (enc_v < 0) { p |= PAD_DOWN; enc_v++; }
	if (enc_h > 0) { p |= PAD_RIGHT; enc_h--; } else if (enc_h < 0) { p |= PAD_LEFT; enc_h++; }
	if (enc_p > 0) { p |= PAD_R2; enc_p--; } else if (enc_p < 0) { p |= PAD_L2; enc_p++; }
	if (enc_tri) { p |= PAD_TRIANGLE; enc_tri = 0; }
	static int cross_held;
	if (enc_x_press && !cross_held) { p |= PAD_CROSS; cross_held = 1; enc_x_press = 0; }
	else if (cross_held && enc_x_release) { cross_held = 0; enc_x_release = 0; }   /* X is down for at least a frame */
	in->pressed |= p;
	in->down |= p | (cross_held ? PAD_CROSS : 0);
}

void midimap_cc(int cc, int val, int ch) {
	int wze = ch == WZE_SHORTCUT_CH && midimap.shift_type == SHIFT_WZE;
	if (wze && cc == 1) { screens_shift(val >= 64); return; }
	if (wze && encoder_cc(cc, val)) return;
	if (midimap_learn == 2 && val >= 64) {
		midimap.shift_type = SHIFT_CC; midimap.shift_num = cc; midimap_learn = 0;
		char s[24]; sprintf(s, "SHIFT = CC %d", cc); screens_say(s);
		return;
	}
	if (midimap.ch && midimap.ch != MIDI_CH_TRACKS && ch != midimap.ch - 1) return;
	if (midimap.ch == MIDI_CH_TRACKS && ch > 3) return;
	if (midimap.shift_type == SHIFT_CC && cc == midimap.shift_num) { shift_held = val >= 64; screens_shift(shift_held); }
}
