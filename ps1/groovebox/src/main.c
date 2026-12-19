/* WZE Groovebox 1.0: the WZE-50 Studio's sound brain on the PSone.
 * The keyboard (WZE-50 MIDI, through WZE Link) plays; SHIFT + key arrives on MIDI channel 16
 * as the Studio's shortcuts; the pad (port 2) does everything too. Sound: the PS1 sound chip:
 * the Studio's synth, its 8 drums (rendered into sound RAM), the SEQ + DRUM sequencer and an
 * FX cloud played into the PS1's own reverb. */
#include <stdint.h>
#include <psxgpu.h>
#include <psxpad.h>

#include "gfx/gfx.h"
#include "io/input.h"
#include "io/events.h"
#include "snd/spu.h"
#include "snd/synth.h"
#include "snd/drums.h"
#include "seq/seq.h"
#include "fx/cloud.h"
#include "sys/clock.h"
#include "sys/wze_hw.h"
#include "ui/ui.h"
#include "ui/screens.h"
#include "io/midimap.h"
#include "io/link.h"
#include "data/intro.h"

static void on_note(int on, int note, int vel, int ch) { midimap_note(on, note, vel, ch); }
static void on_cc(int cc, int val, int ch) { midimap_cc(cc, val, ch); }

int main(int argc, const char *argv[]) {
	(void) argc; (void) argv;
	ui_init();
	spu_init();
	synth_init();
	drums_init();
	clock_init();
	seq_init();
	input_init();
	input_set_cc_cb(on_cc);
	wze_hw_init();
	spu_master(90);

	input_frame(0);
	/* Started by the WZE loader (1.1)? It has already played the intro while loading us. */
	volatile uint32_t *boot_flag = (volatile uint32_t *) 0x1F8003F0;   /* scratchpad */
	if (*boot_flag == 0x49455A57u) *boot_flag = 0;                      /* "WZEI" */
	else intro_run(input_any_pressed);
	screens_init();

	uint32_t frame = 0;
	while (1) {
#ifdef AUTOTEST
#include "autotest.inc"
#endif
#ifdef SHOTS
#include "shots.inc"
#endif
#ifdef ENCTEST
#include "enctest.inc"
#endif
#ifdef TRKTEST
#include "trktest.inc"
#endif
#ifdef RECTEST
#include "rectest.inc"
#endif
		Input in = input_frame(on_note);
		midimap_encoder_apply(&in);                /* WZE-50 encoder turns/clicks as pad presses */
		screens_pad(&in);
		cloud_update();
		if (sys_ms - screens_drum_edit_ms() > 250) drums_service();
		screens_draw();
		{ char st[64]; screens_status(st, sizeof st); link_status(st); }   /* the keyboard's screen */
		frame++;
	}
}
