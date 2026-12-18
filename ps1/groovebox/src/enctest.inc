/* ENCTEST script (sh build.sh ENCTEST, 1.2.1 layout): the WZE-50 encoder's MIDI (channel 16 CCs),
 * frames counted from the end of the intro. Screenshots should show:
 * 100 HOME, SOUNDS selected · 200 SOUNDS > ENV open (click = X) · 300 SOUNDS > TONE (LEFT/RIGHT
 * mode, turned past the last value) · 400 track CHORDS (SHIFT + turn) · 500 TONE raised by 2 ·
 * 600 back on HOME (hold click) */
{
	static const struct { int16_t f; uint8_t p[6]; } cc[] = {
		{ 40,  { 0xBF, 4, 0, 0xBF, 2, 63 } },           /* mode UP/DOWN, turn one click down: SOUNDS */
		{ 150, { 0xBF, 7, 127, 0xBF, 7, 0 } },          /* click = X (press + release in one packet): open */
		{ 250, { 0xBF, 4, 127, 0xBF, 3, 68 } },         /* SHIFT + click: LEFT/RIGHT, turn 4 right: next page */
		{ 350, { 0xBF, 6, 63, 0, 0, 0 } },              /* SHIFT + turn back: track LEAD -> CHORDS */
		{ 450, { 0xBF, 4, 0, 0xBF, 2, 66 } },           /* UP/DOWN, two clicks up */
		{ 550, { 0xBF, 5, 127, 0, 0, 0 } },             /* hold click: HOME */
	};
	for (unsigned i = 0; i < sizeof(cc) / sizeof(cc[0]); i++) if (cc[i].f == (int) frame) input_midi_inject(cc[i].p);
}
