/* Drawing layer: double-buffered 368x240 screen, lines, boxes, filled tiles, 8x8 text.
 * Colours are 24-bit 0xRRGGBB; the *_g versions take a grey level 0-255.
 * Order inside a frame: tiles at the back, lines in the middle, text on top. */
#pragma once
#include <stdint.h>

#define GFX_W 368
#define GFX_H 240

/* Face-button colours (PS1 symbols): the plan's "colour = which button changes it". */
#define COL_TRI    0x40d070   /* △ green */
#define COL_CIR    0xe05050   /* ○ red   */
#define COL_CRS    0x5080f0   /* ✕ blue  */
#define COL_SQR    0xe070c0   /* □ pink  */
#define COL_WHITE  0xc8c8c8
#define COL_GREY   0x5a5a5a
#define COL_DIM    0x2d2d2d

void gfx_init(void);                    /* video mode (PAL/NTSC from the BIOS), buffers, font */
int  gfx_is_pal(void);
void gfx_begin(void);                   /* start a new frame */
void gfx_end(void);                     /* wait for vsync, show the frame */
int  gfx_room(int bytes);               /* 1 if that many more primitive bytes fit this frame */

void gfx_line(int x0, int y0, int x1, int y1, uint32_t rgb);
void gfx_rect(int x, int y, int w, int h, uint32_t rgb);    /* outline */
void gfx_fill(int x, int y, int w, int h, uint32_t rgb);    /* solid */
void gfx_text(int x, int y, const char *s, uint32_t rgb);
void gfx_text_r(int right_x, int y, const char *s, uint32_t rgb);
void gfx_text_c(int centre_x, int y, const char *s, uint32_t rgb);
void gfx_circle(int cx, int cy, int r, uint32_t rgb);       /* 32-segment outline */
void gfx_tri(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t rgb);   /* solid triangle (back layer) */
void gfx_raster_bar(void);              /* debug builds: bar showing how much of the frame was used */

/* Stroke font (gfx/stroke.c): letters made of lines, any size. Returns the width used. */
int gfx_stroke_text(int x, int y, const char *s, int w, int h, uint32_t rgb);
int gfx_stroke_width(const char *s, int w);

static inline uint32_t gfx_grey(int g) { return (uint32_t) g * 0x010101u; }
/* Scale a colour by 0-256 (fades). */
static inline uint32_t gfx_scale(uint32_t rgb, int k) {
	return ((((rgb >> 16) & 255) * k >> 8) << 16) | ((((rgb >> 8) & 255) * k >> 8) << 8) | ((rgb & 255) * k >> 8);
}
