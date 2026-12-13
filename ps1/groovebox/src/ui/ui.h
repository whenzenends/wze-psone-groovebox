/* Raw frame access for full-screen effects (the WZE intro). 368x240, black background. */
#pragma once
void ui_init(void);
void ui_frame_begin(void);
void ui_fill(int x, int y, int w, int h, int grey);   /* solid rect, grey 0-255 */
void ui_frame_end(void);                             /* waits for vsync and shows the frame */
