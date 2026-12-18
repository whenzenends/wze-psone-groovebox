/* TRKTEST script (sh build.sh TRKTEST, 1.2.1): four tracks, chords, LOOPER, the new controls.
 * Frames counted from the end of the intro. Pad bits: SELECT 0, UP 4, RIGHT 5, DOWN 6, LEFT 7,
 * L2 8, R2 9, L1 10, R1 11, TRI 12, CIR 13, X 14, SQR 15 */
{
	static const struct { int16_t f; uint8_t p[6]; } mid[] = {
		{ 80,  { 0x90, 60, 100, 0, 0, 0 } }, { 100, { 0x90, 65, 100, 0, 0, 0 } },   /* CHORDS: C, then F over it */
		{ 130, { 0x80, 60, 0, 0, 0, 0 } },   { 140, { 0x80, 65, 0, 0, 0, 0 } },
		{ 170, { 0x90, 57, 100, 0, 0, 0 } }, { 200, { 0x80, 57, 0, 0, 0, 0 } },      /* BASS */
		{ 240, { 0x90, 53, 100, 0, 0, 0 } }, { 242, { 0x80, 53, 0, 0, 0, 0 } },      /* DRUM: kick */
		{ 600, { 0xBF, 6, 65, 0, 0, 0 } },                                           /* encoder SHIFT + turn: next track */
		{ 760, { 0x90, 60, 100, 0, 0, 0 } }, { 800, { 0x80, 60, 0, 0, 0, 0 } },      /* LEAD take */
		{ 840, { 0x90, 96, 100, 0, 0, 0 } }, { 880, { 0x80, 96, 0, 0, 0, 0 } },      /* a note above the 32 keys: recorded too */
		{ 960, { 0x90, 57, 100, 0, 0, 0 } }, { 975, { 0x80, 57, 0, 0, 0, 0 } },      /* CHORDS take */
		{ 1000, { 0x90, 60, 100, 0, 0, 0 } }, { 1015, { 0x80, 60, 0, 0, 0, 0 } },
		{ 1200, { 0xBF, 7, 127, 0xBF, 7, 0 } },                                      /* encoder click = X: open */
	};
	for (unsigned i = 0; i < sizeof(mid) / sizeof(mid[0]); i++) if (mid[i].f == (int) frame) input_midi_inject(mid[i].p);
	static const struct { int16_t f; uint8_t b; } pad[] = {
		{ 30, 14 },                 /* X: open TRACKS */
		{ 60, 6 },                  /* DOWN on TRACK: CHORDS */
		{ 150, 6 },                 /* BASS */
		{ 220, 6 },                 /* DRUM */
		{ 300, 14 },                /* X: open its sound = DRUM > KIT */
		{ 360, 12 },                /* HOME */
		{ 380, 9 },                 /* R2: BASS */
		{ 410, 14 },                /* SOUNDS: BASS > ENV */
		{ 430, 10 },                /* L1: TRACK page */
		{ 480, 9 },                 /* R2: CHORDS */
		{ 560, 5 }, { 570, 5 }, { 580, 5 },   /* RIGHT x3: past the last value = next page (ENV) */
		{ 650, 12 }, { 670, 5 }, { 680, 5 }, { 690, 5 }, { 700, 14 },   /* HOME, LOOPER tile, open */
		{ 730, 15 },                /* SQUARE: loop rec (LEAD) */
		{ 920, 8 },                 /* L2: CHORDS, still in LOOPER */
		{ 1100, 15 },               /* rec off */
		{ 1120, 12 }, { 1130, 7 }, { 1140, 7 }, { 1150, 7 }, { 1160, 7 }, { 1170, 14 },  /* HOME -> TRACKS */
		{ 1260, 12 },
	};
	for (unsigned i = 0; i < sizeof(pad) / sizeof(pad[0]); i++) {
		if (pad[i].f == (int) frame) ev_push(EV_BTN_DOWN, pad[i].b, 0, 0);
		if (pad[i].f + 1 == (int) frame) ev_push(EV_BTN_UP, pad[i].b, 0, 0);
	}
}
