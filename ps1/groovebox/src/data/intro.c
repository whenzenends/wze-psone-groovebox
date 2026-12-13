/* WhenZenEnds intro: the PS1 version of whenzenends_intro_on_black.mp4.
 *
 *     0 -  300 ms  the dot-matrix figure flickers in
 *   300 - 1950 ms  noise words pop up around it (RING, BEEP, HONK, KNOCK ...)
 *  1950 - 2350 ms  the words collapse onto the figure
 *  2350 - 2550 ms  burst into a cloud of dots (the loud hit in the soundtrack)
 *  2550 - 3300 ms  the cloud drifts down and settles under the figure
 *  3300 - 3650 ms  the dots fly into the WHENZENENDS wordmark
 *  3650 - 4700 ms  hold, then fade to black
 *
 * Sound: the intro soundtrack played by the engine's own waveforms (snd/score.c, data/intro_score.h).
 * Timing runs on sys_ms (1 kHz), so it is the same length on PAL and NTSC.
 * Any button skips (presses in the first half second are ignored, so the
 * ✕ used to start the memory card doesn't skip it). */
#include <stdint.h>
#include <string.h>

#include "data/intro.h"
#include "ui/ui.h"
#include "sys/clock.h"
#include "snd/spu.h"
#include "data/wze_intro.h"
#include "snd/score.h"

#define SCREEN_W 368
#define SCREEN_H 240

/* Layout: figure 35x47 dots (pitch 3), wordmark 65x7 dots (pitch 5) */
#define FIG_P    3
#define FIG_X0   ((SCREEN_W - WZE_FIG_W * FIG_P) / 2)
#define FIG_Y0   20
#define FIG_CX   (SCREEN_W / 2)
#define FIG_CY   (FIG_Y0 + WZE_FIG_H * FIG_P / 2)
#define WORD_P   5
#define WORD_X0  ((SCREEN_W - WZE_WORD_W * WORD_P) / 2)
#define WORD_Y0  (FIG_Y0 + WZE_FIG_H * FIG_P + 26)

enum {
	T_FIG_IN = 300, T_WORDS_END = 1950, T_COLLAPSE = 2350, T_EXPLODE = 2550,
	T_SETTLE = 3300, T_FORM = 3650, T_FADE = 4300, T_END = 4700
};

/* ------------------------------------------------------------------------ */

static uint32_t rng_state = 0x57e2e1d5;
static int rnd(int n) {                       /* 0..n-1 */
	rng_state = rng_state * 1103515245u + 12345u;
	return (int) ((rng_state >> 16) % (uint32_t) n);
}
static uint32_t hash(uint32_t a, uint32_t b) {
	uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca77u;
	h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
	return h;
}
/* smoothstep, t and result in 0..1024 */
static int ease(int t) {
	if (t <= 0) return 0;
	if (t >= 1024) return 1024;
	return (int) (((int64_t) t * t * (3 * 1024 - 2 * t)) >> 20);
}
static int phase(uint32_t t, int a, int b) {  /* 0..1024 progress of t through [a,b] */
	if ((int) t <= a) return 0;
	if ((int) t >= b) return 1024;
	return (int) (((int) t - a) * 1024 / (b - a));
}
static int lerp(int a, int b, int k) { return a + (((b - a) * k) >> 10); }

static int fig_on(int x, int y) { return wze_fig_bits[y * WZE_FIG_BPR + (x >> 3)] & (0x80 >> (x & 7)); }
static int word_on(int x, int y) { return wze_word_bits[y * WZE_WORD_BPR + (x >> 3)] & (0x80 >> (x & 7)); }

/* ------------------------------------------------------------------------ */
/* 5x7 dot font: the wordmark's own letters where it has them, the rest drawn to match */

static const struct { char c; uint8_t rows[7]; } glyphs[] = {
	{ 'R', { 0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11 } },
	{ 'I', { 0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1f } },
	{ 'G', { 0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f } },
	{ 'B', { 0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e } },
	{ 'P', { 0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10 } },
	{ 'O', { 0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e } },
	{ 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } },
	{ 'C', { 0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e } },
	{ '!', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 } },
	{ '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04 } },
};
static const char word_letters[] = "WHENZENENDS";   /* letter k sits at wordmark column 6k */

static int glyph_on(char c, int x, int y) {
	for (int k = 0; word_letters[k]; k++)
		if (word_letters[k] == c) return word_on(k * 6 + x, y);
	for (unsigned i = 0; i < sizeof(glyphs) / sizeof(glyphs[0]); i++)
		if (glyphs[i].c == c) return glyphs[i].rows[y] & (0x10 >> x);
	return 0;
}

typedef struct { int16_t at; int16_t x, y; uint8_t big; const char *s; } Word;
static const Word words[] = {
	{  300,  60,  30, 0, "RING"   }, {  600, 290, 105, 0, "BEEP"   },
	{  850,  40, 130, 0, "PING"   }, { 1000, 230,  14, 0, "WRRR"   },
	{ 1100,  70, 190, 0, "!!"     }, { 1150, 205, 205, 0, "BZZZ"   },
	{ 1250, 250,  40, 1, "HONK"   }, { 1350,  25, 170, 0, "DING"   },
	{ 1450,  10,  70, 1, "KNOCK"  }, { 1500, 300, 150, 0, "BEEP"   },
	{ 1550, 300,  22, 0, "RING"   }, { 1600, 240, 180, 0, "......" },
	{ 1650, 280,  75, 1, "HONK"   }, { 1700, 100, 215, 0, "PING"   },
	{ 1750, 310, 192, 0, "DING"   }, { 1800,  20, 215, 0, "......" },
	{ 1850, 170,   6, 0, "!!"     }, { 1900, 110,  16, 0, "BZZZ"   },
};
#define NUM_WORDS (sizeof(words) / sizeof(words[0]))

/* draw a word with its top-left at (x,y); p = dot pitch */
static void draw_word(const char *s, int x, int y, int p, int c) {
	int d = p > 2 ? p - 1 : 2;
	for (; *s; s++, x += 6 * p)
		for (int gy = 0; gy < 7; gy++)
			for (int gx = 0; gx < 5; gx++)
				if (glyph_on(*s, gx, gy)) ui_fill(x + gx * p, y + gy * p, d, d, c);
}

/* ------------------------------------------------------------------------ */
/* Particles                                                                 */

#define MAX_PARTS 640
typedef struct { int16_t ox, oy, ex, ey, sx, sy, tx, ty; uint8_t c, target; } Part;
static Part parts[MAX_PARTS];
static int num_parts = 0;

static void ellipse_point(int cx, int cy, int rx, int ry, int16_t *x, int16_t *y) {
	int u, v;
	do { u = rnd(2049) - 1024; v = rnd(2049) - 1024; } while (u * u + v * v > 1024 * 1024);
	*x = (int16_t) (cx + rx * u / 1024);
	*y = (int16_t) (cy + ry * v / 1024);
}

static void make_particles(void) {
	num_parts = 0;
	for (int y = 0; y < WZE_WORD_H; y++)            /* one per wordmark dot ... */
		for (int x = 0; x < WZE_WORD_W; x++)
			if (word_on(x, y) && num_parts < MAX_PARTS) {
				Part *p = &parts[num_parts++];
				p->tx = (int16_t) (WORD_X0 + x * WORD_P);
				p->ty = (int16_t) (WORD_Y0 + y * WORD_P);
				p->target = 1;
			}
	int extra = num_parts + 220 > MAX_PARTS ? MAX_PARTS : num_parts + 220;
	while (num_parts < extra) parts[num_parts++].target = 0;   /* ... plus dust that fades */
	for (int i = 0; i < num_parts; i++) {
		Part *p = &parts[i];
		ellipse_point(FIG_CX, FIG_CY, 28, 34, &p->ox, &p->oy);
		ellipse_point(FIG_CX, FIG_CY + 12, 176, 62, &p->ex, &p->ey);
		ellipse_point(FIG_CX, WORD_Y0 - 4, 166, 24, &p->sx, &p->sy);
		if (!p->target) { p->tx = p->sx; p->ty = (int16_t) (p->sy + 10 + rnd(20)); }
		p->c = (uint8_t) (150 + rnd(100));
	}
}

/* ------------------------------------------------------------------------ */

static int fade_c(int c, uint32_t t) {
	if (t < T_FADE) return c;
	if (t >= T_END) return 0;
	return c * (int) (T_END - t) / (T_END - T_FADE);
}

static void draw_figure(uint32_t t, int frame) {
	int c = fade_c(230, t);
	for (int y = 0; y < WZE_FIG_H; y++)
		for (int x = 0; x < WZE_FIG_W; x++) {
			if (!fig_on(x, y)) continue;
			int dx = 0;
			if (t < T_FIG_IN) {                  /* flicker in: more dots each frame */
				uint32_t h = hash((uint32_t) (y * 64 + x), (uint32_t) (frame >> 1));
				if ((int) (h & 1023) > (int) (t * 1024 / T_FIG_IN)) continue;
				dx = (int) ((h >> 10) % 3) - 1;
			}
			ui_fill(FIG_X0 + x * FIG_P + dx, FIG_Y0 + y * FIG_P, FIG_P - 1, FIG_P - 1, c);
		}
	/* stray glitch dots while it forms */
	if (t < T_FIG_IN)
		for (int i = 0; i < 40; i++) {
			uint32_t h = hash((uint32_t) i, (uint32_t) frame);
			ui_fill(FIG_X0 - 12 + (int) (h % 130), FIG_Y0 + (int) ((h >> 8) % 150), 2, 2, 120);
		}
}

static void draw_words(uint32_t t, int frame) {
	int k = phase(t, T_WORDS_END, T_COLLAPSE);       /* 0 = in place, 1024 = on the figure */
	int e = ease(k);
	for (unsigned i = 0; i < NUM_WORDS; i++) {
		const Word *w = &words[i];
		if ((int) t < w->at) break;
		int p = w->big ? 3 : 2;
		int len = (int) strlen(w->s);
		int ww = (len * 6 - 1) * p, wh = 7 * p;
		int x = w->x, y = w->y;
		if (x + ww > SCREEN_W - 2) x = SCREEN_W - 2 - ww;
		if (y + wh > SCREEN_H - 2) y = SCREEN_H - 2 - wh;
		int age = (int) t - w->at;
		int c = age < 80 ? 255 : 215;                  /* bright flash as it appears */
		if (k > 0) {                                   /* collapse with a shake */
			x = lerp(x, FIG_CX - ww / 2, e) + (int) (hash(i, (uint32_t) frame) % 5) - 2;
			y = lerp(y, FIG_CY - wh / 2, e) + (int) (hash(i + 99, (uint32_t) frame) % 5) - 2;
			p = e > 700 ? 2 : p;
		}
		draw_word(w->s, x, y, p, c);
	}
}

static void draw_particles(uint32_t t) {
	int kx = ease(phase(t, T_COLLAPSE, T_EXPLODE));
	int ks = ease(phase(t, T_EXPLODE, T_SETTLE));
	int kf = ease(phase(t, T_SETTLE, T_FORM));
	for (int i = 0; i < num_parts; i++) {
		const Part *p = &parts[i];
		int x, y, c = p->c;
		if (t < T_EXPLODE)     { x = lerp(p->ox, p->ex, kx); y = lerp(p->oy, p->ey, kx); }
		else if (t < T_SETTLE) { x = lerp(p->ex, p->sx, ks); y = lerp(p->ey, p->sy, ks); }
		else {
			x = lerp(p->sx, p->tx, kf); y = lerp(p->sy, p->ty, kf);
			if (!p->target) c = c * (1024 - kf) >> 10;
			else            c = lerp(c, 230, kf);
		}
		if (c > 8) ui_fill(x, y, 2, 2, c);
	}
}

static void draw_wordmark(uint32_t t) {
	int c = fade_c(230, t);
	for (int y = 0; y < WZE_WORD_H; y++)
		for (int x = 0; x < WZE_WORD_W; x++)
			if (word_on(x, y))
				ui_fill(WORD_X0 + x * WORD_P, WORD_Y0 + y * WORD_P, WORD_P - 1, WORD_P - 1, c);
}

void intro_run(int (*any_button)(void)) {
	make_particles();
	score_start();                                    /* 0.6: the soundtrack, played by the engine */
	uint32_t t0 = sys_ms;
	for (int frame = 0;; frame++) {
		uint32_t t = sys_ms - t0;
		int pressed = any_button();
		if (t >= T_END || (pressed && t > 500)) break;

		ui_frame_begin();
		draw_figure(t, frame);
		if (t >= T_FIG_IN && t < T_COLLAPSE) draw_words(t, frame);
		if (t >= T_COLLAPSE && t < T_FORM)   draw_particles(t);
		if (t >= T_FORM)                     draw_wordmark(t);
		ui_frame_end();
	}
	score_stop();
	ui_frame_begin();                                 /* one black frame before the UI */
	ui_frame_end();
}
