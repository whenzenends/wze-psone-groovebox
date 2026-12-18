/* WZE Groovebox 1.1: messages to the MIDI keyboard through WZE Link 0.5 (see link.c). */
#pragma once
/* Call once per frame with the current status text (screens_status). Sends it when it changes
 * (at most every 60 ms) and again every second. Does nothing harmful without WZE Link 0.5. */
void link_status(const char *status);
int  link_ok(void);    /* 1 while WZE Link takes the messages */
