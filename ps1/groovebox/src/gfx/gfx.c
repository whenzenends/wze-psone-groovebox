/* Drawing layer (see gfx.h). Moved out of ui.c in 0.5 so every screen and the WZE Lab share it. */
#include <stdint.h>
#include <string.h>
#include <psxgpu.h>

#include "gfx/gfx.h"

#define OT_LEN   4            /* 3 = tiles, 2 = lines, 0 = text (drawn last) */
#define PRI_SIZE 49152        /* room for the intro's dots (one TILE each) */

typedef struct { DISPENV disp; DRAWENV draw; uint32_t ot[OT_LEN]; uint8_t pri[PRI_SIZE]; } Buffer;
static Buffer buf[2];
static int cur_buf = 0;
static uint8_t *nextpri;
static int pal_mode = 0;

extern uint16_t _font_tpage, _font_clut;   /* set by FntLoad() */

#define R(c) (((c) >> 16) & 255)
#define G(c) (((c) >> 8) & 255)
#define B(c) ((c) & 255)

int gfx_room(int bytes) { return nextpri + bytes <= buf[cur_buf].pri + PRI_SIZE; }

void gfx_line(int x0, int y0, int x1, int y1, uint32_t c) {
	if (!gfx_room(sizeof(LINE_F2))) return;
	LINE_F2 *l = (LINE_F2 *) nextpri;
	setLineF2(l);
	setXY2(l, x0, y0, x1, y1);
	setRGB0(l, R(c), G(c), B(c));
	addPrim(buf[cur_buf].ot + 2, l);
	nextpri += sizeof(LINE_F2);
}

void gfx_rect(int x, int y, int w, int h, uint32_t c) {
	gfx_line(x, y, x + w - 1, y, c);
	gfx_line(x + w - 1, y, x + w - 1, y + h - 1, c);
	gfx_line(x + w - 1, y + h - 1, x, y + h - 1, c);
	gfx_line(x, y + h - 1, x, y, c);
}

void gfx_fill(int x, int y, int w, int h, uint32_t c) {
	if (!gfx_room(sizeof(TILE))) return;
	TILE *t = (TILE *) nextpri;
	setTile(t);
	setXY0(t, x, y);
	setWH(t, w, h);
	setRGB0(t, R(c), G(c), B(c));
	addPrim(buf[cur_buf].ot + 3, t);
	nextpri += sizeof(TILE);
}

/* 8x8 text in any colour (black = cut-out text on a filled box). */
void gfx_tri(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t c) {
	if (!gfx_room(sizeof(POLY_F3))) return;
	POLY_F3 *p = (POLY_F3 *) nextpri;
	setPolyF3(p);
	setXY3(p, x0, y0, x1, y1, x2, y2);
	setRGB0(p, R(c), G(c), B(c));
	addPrim(buf[cur_buf].ot + 3, p);
	nextpri += sizeof(POLY_F3);
}

void gfx_text(int x, int y, const char *s, uint32_t c) {
	uint32_t *ot = buf[cur_buf].ot + 0;
	for (; *s; s++, x += 8) {
		int i = (*s >= 'a' && *s <= 'z' ? *s - 32 : *s) - ' ';
		if (i <= 0) continue;
		i--;
		if (!gfx_room(sizeof(SPRT_8) + sizeof(DR_TPAGE))) return;
		SPRT_8 *sp = (SPRT_8 *) nextpri;
		setSprt8(sp);
		setShadeTex(sp, 0);
		setSemiTrans(sp, 1);
		setRGB0(sp, R(c), G(c), B(c));
		setXY0(sp, x, y);
		setUV0(sp, (i % 16) * 8, (i / 16) * 8);
		sp->clut = _font_clut;
		addPrim(ot, sp);
		nextpri += sizeof(SPRT_8);
	}
	if (!gfx_room(sizeof(DR_TPAGE))) return;
	DR_TPAGE *tp = (DR_TPAGE *) nextpri;   /* font texture page, drawn before the sprites */
	tp->code[0] = _font_tpage;
	setlen(tp, 1);
	setcode(tp, 0xe1);
	addPrim(ot, tp);
	nextpri += sizeof(DR_TPAGE);
}

void gfx_text_r(int right_x, int y, const char *s, uint32_t c) { gfx_text(right_x - 8 * (int) strlen(s), y, s, c); }
void gfx_text_c(int cx, int y, const char *s, uint32_t c) { gfx_text(cx - 4 * (int) strlen(s), y, s, c); }

/* sin table for 32 segments, x 1024 */
static const int16_t sin32[32] = {
	0, 200, 392, 569, 724, 851, 946, 1004, 1024, 1004, 946, 851, 724, 569, 392, 200,
	0, -200, -392, -569, -724, -851, -946, -1004, -1024, -1004, -946, -851, -724, -569, -392, -200 };

void gfx_circle(int cx, int cy, int r, uint32_t c) {
	if (r <= 0) return;
	int px = cx + r, py = cy;
	for (int i = 1; i <= 32; i++) {
		int k = i & 31;
		int x = cx + (r * sin32[(k + 8) & 31]) / 1024;
		int y = cy + (r * sin32[k]) / 1024;
		gfx_line(px, py, x, y, c);
		px = x; py = y;
	}
}

/* PAL or NTSC? The BIOS version string at the end of the ROM ends with the
 * region letter ("System ROM Version 4.5 05/25/00 E" on a European PSone).
 * Without that string (other BIOSes) we keep what the GPU was set to. */
static int bios_is_pal(void) {
	const char *rom = (const char *) 0xbfc7ff00;
	for (int i = 0; i < 0xc0; i++) {
		if (memcmp(rom + i, "System ROM Version", 18)) continue;
		for (int j = i + 18; j < 0xff && rom[j] >= ' '; j++)
			if (rom[j] == ' ' && (rom[j + 1] == 'E' || rom[j + 1] == 'A' || rom[j + 1] == 'J') &&
			    (rom[j + 2] < ' ')) return rom[j + 1] == 'E';
		return -1;
	}
	return -1;
}

void gfx_init(void) {
	ResetGraph(0);    /* picks up the mode the BIOS left the GPU in */
#ifdef FORCE_PAL
	SetVideoMode(MODE_PAL);
	pal_mode = 1;
#else
	int pal = bios_is_pal();
	if (pal >= 0) SetVideoMode(pal ? MODE_PAL : MODE_NTSC);
	pal_mode = GetVideoMode() == MODE_PAL;
#endif
	for (int i = 0; i < 2; i++) {
		SetDefDispEnv(&buf[i].disp, i ? 0 : GFX_W, 0, GFX_W, GFX_H);
		SetDefDrawEnv(&buf[i].draw, i ? GFX_W : 0, 0, GFX_W, GFX_H);
		setRGB0(&buf[i].draw, 0, 0, 0);
		buf[i].draw.isbg = 1;
		buf[i].draw.dtd  = 0;
	}
	FntLoad(960, 0);
}

int gfx_is_pal(void) { return pal_mode; }

void gfx_begin(void) {
	ClearOTagR(buf[cur_buf].ot, OT_LEN);
	nextpri = buf[cur_buf].pri;
}

/* Debug: how much of the frame the CPU used before vsync, as a bar on the left edge
 * (full height = one whole frame). Only drawn in builds with -DRASTER_BAR. */
void gfx_raster_bar(void) {
#ifdef RASTER_BAR
	int lines = VSync(1);                    /* scanlines since the last vsync */
	int h = lines * GFX_H / (pal_mode ? 312 : 262);
	gfx_fill(0, 0, 3, h > GFX_H ? GFX_H : h, 0xff4040);
#endif
}

void gfx_end(void) {
	Buffer *b = &buf[cur_buf];
	DrawSync(0);
	VSync(0);
	PutDispEnv(&b->disp);
	DrawOTagEnv(&b->ot[OT_LEN - 1], &b->draw);
	SetDispMask(1);
	cur_buf ^= 1;
}
