/* Drawing shim used by the WZE intro (data/intro.c). */
#include <stdint.h>
#include "ui/ui.h"
#include "gfx/gfx.h"

void ui_init(void) { gfx_init(); }
void ui_frame_begin(void) { gfx_begin(); }
void ui_fill(int x, int y, int w, int h, int c) { gfx_fill(x, y, w, h, gfx_grey(c)); }
void ui_frame_end(void) { gfx_end(); }
