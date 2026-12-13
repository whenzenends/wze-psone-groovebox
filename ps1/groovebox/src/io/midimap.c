/* WZE Groovebox 1.0 MIDI map (see midimap.h) */
#include <stdio.h>
#include "io/midimap.h"
#include "seq/seq.h"
#include "snd/synth.h"
#include "fx/cloud.h"
#include "ui/screens.h"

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
	if (ch == WZE_SHORTCUT_CH && midimap.ch != 16) { screens_shortcut(note, on); return; }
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
	if (midimap.ch && ch != midimap.ch - 1) return;
	if (midimap.shift_type == SHIFT_NOTE && note == midimap.shift_num) { shift_held = on; screens_shift(on); return; }
	int key = note - midimap.base;
	if (shift_held) { screens_shortcut(key, on); return; }
	if (on) cloud_particle(note * 21, 3, 0xc8c8c8);
	if (key >= 0 && key < 32) seq_key(key, on, vel);
	else if (!screens_drum_view()) synth_note(on, note, vel);          /* notes outside the 32 keys still play */
}

void midimap_cc(int cc, int val, int ch) {
	if (ch == WZE_SHORTCUT_CH && cc == 1) { screens_shift(val >= 64); return; }
	if (midimap_learn == 2 && val >= 64) {
		midimap.shift_type = SHIFT_CC; midimap.shift_num = cc; midimap_learn = 0;
		char s[24]; sprintf(s, "SHIFT = CC %d", cc); screens_say(s);
		return;
	}
	if (midimap.ch && ch != midimap.ch - 1) return;
	if (midimap.shift_type == SHIFT_CC && cc == midimap.shift_num) { shift_held = val >= 64; screens_shift(shift_held); }
}
