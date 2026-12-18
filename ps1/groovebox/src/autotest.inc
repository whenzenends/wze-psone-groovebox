/* AUTOTEST script (included in main's loop): frame numbers count from the end of the intro.
 * Pad bits: SELECT 0, START 3, UP 4, RIGHT 5, DOWN 6, LEFT 7, L1 10, R1 11, TRI 12, CIR 13, X 14, SQR 15 */
{
	static const struct { int16_t f; uint8_t p[6]; } mid[] = {
		{ 30,  { 0x90, 60, 100, 0x90, 64, 100 } },
		{ 60,  { 0x80, 60, 0, 0x80, 64, 0 } },          /* two note-offs in one packet: the stuck-note case */
		{ 205, { 0x90, 53, 100, 0x90, 61, 100 } }, { 207, { 0x80, 53, 0, 0x80, 61, 0 } },   /* keys 1 and 9 = kick steps */
		{ 330, { 0x90, 60, 100, 0, 0, 0 } }, { 345, { 0x80, 60, 0, 0, 0, 0 } },            /* looper pass 1, free timing */
		{ 362, { 0x90, 64, 100, 0, 0, 0 } }, { 370, { 0x80, 64, 0, 0, 0, 0 } },
		{ 401, { 0x90, 67, 100, 0x90, 71, 100 } }, { 430, { 0x80, 67, 0, 0x80, 71, 0 } },
		{ 560, { 0x90, 76, 100, 0, 0, 0 } }, { 575, { 0x80, 76, 0, 0, 0, 0 } },            /* pass 2 overdub */
		{ 980, { 0x90, 48, 100, 0, 0, 0 } }, { 982, { 0x80, 48, 0, 0, 0, 0 } },            /* MIDI learn: lowest key */
		{ 990, { 0x90, 36, 100, 0, 0, 0 } }, { 992, { 0x80, 36, 0, 0, 0, 0 } },            /* ... and SHIFT */
	};
	for (unsigned i = 0; i < sizeof(mid) / sizeof(mid[0]); i++) if (mid[i].f == (int) frame) input_midi_inject(mid[i].p);
	static const struct { int16_t f; uint8_t b; } pad[] = {
		{ 145, 9 },                                            /* 1.2: R2 -> the DRUM track */
		{ 150, 5 }, { 155, 5 }, { 160, 5 }, { 165, 14 },      /* HOME -> STEPS = DRUM (STEPS page) */
		{ 170, 6 },                                            /* DOWN: SNARE */
		{ 180, 5 }, { 183, 5 }, { 186, 5 }, { 189, 5 },        /* cursor to step 5 */
		{ 192, 14 }, { 195, 14 },                              /* X X: accent */
		{ 200, 4 },                                            /* UP: KICK */
		{ 215, 0 },                                            /* SELECT: drum play */
		{ 300, 12 }, { 305, 8 }, { 307, 5 }, { 310, 14 },     /* HOME, L2 -> LEAD, RIGHT -> LOOPER, open (1.2.1) */
		{ 320, 15 },                                           /* SQUARE: loop rec */
		{ 650, 15 },                                           /* rec off */
		{ 950, 12 }, { 955, 5 }, { 965, 14 },                  /* -> SETTINGS */
		{ 970, 11 },                                           /* R1: MIDI page */
		{ 975, 14 },                                           /* X: learn */
	};
	for (unsigned i = 0; i < sizeof(pad) / sizeof(pad[0]); i++) {
		if (pad[i].f == (int) frame) ev_push(EV_BTN_DOWN, pad[i].b, 0, 0);
		if (pad[i].f + 1 == (int) frame) ev_push(EV_BTN_UP, pad[i].b, 0, 0);
	}
	if (frame == 880) ev_push(EV_BTN_DOWN, 13, 0, 0);          /* CIRCLE tap: undo the last pass */
	if (frame == 883) ev_push(EV_BTN_UP, 13, 0, 0);
}
