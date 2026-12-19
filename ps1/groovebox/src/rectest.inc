/* RECTEST (1.2.2): record follows the screen. LOOPER: loop rec, a note -> the take.
 * STEPS: SQUARE = step rec (stops loop rec), a note -> the steps, not the loop. SOUNDS: SQUARE = a hint. */
{
	static const struct { int16_t f; uint8_t p[6]; } mid[] = {
		{ 120, { 0x90, 60, 100, 0, 0, 0 } }, { 140, { 0x80, 60, 0, 0, 0, 0 } },      /* into the LEAD take */
		{ 300, { 0x90, 64, 100, 0, 0, 0 } }, { 320, { 0x80, 64, 0, 0, 0, 0 } },      /* into step 1 */
		{ 340, { 0x90, 67, 100, 0, 0, 0 } }, { 360, { 0x80, 67, 0, 0, 0, 0 } },      /* into step 2 */
	};
	for (unsigned i = 0; i < sizeof(mid) / sizeof(mid[0]); i++) if (mid[i].f == (int) frame) input_midi_inject(mid[i].p);
	static const struct { int16_t f; uint8_t b; } pad[] = {
		{ 30, 5 }, { 35, 5 }, { 40, 5 }, { 45, 5 }, { 50, 14 },   /* HOME -> LOOPER */
		{ 80, 15 },                                                /* SQUARE: loop rec */
		{ 200, 12 }, { 210, 7 }, { 220, 14 },                      /* HOME, STEPS (LEAD) */
		{ 260, 15 },                                               /* SQUARE: step rec */
		{ 420, 12 }, { 430, 5 }, { 440, 14 },                      /* HOME, LOOPER: still 1 note in the LEAD take */
		{ 500, 12 }, { 510, 7 }, { 515, 7 }, { 518, 7 }, { 525, 14 }, { 560, 15 },   /* SOUNDS: SQUARE = hint */
	};
	for (unsigned i = 0; i < sizeof(pad) / sizeof(pad[0]); i++) {
		if (pad[i].f == (int) frame) ev_push(EV_BTN_DOWN, pad[i].b, 0, 0);
		if (pad[i].f + 1 == (int) frame) ev_push(EV_BTN_UP, pad[i].b, 0, 0);
	}
}
