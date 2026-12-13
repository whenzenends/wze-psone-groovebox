/* Event queue: one way in for everything that plays or edits the Groovebox.
 * The pad, test scripts and (from 0.9) MIDI from the Pico all push the same events;
 * the main loop pops them. Safe to push from an interrupt. */
#pragma once
#include <stdint.h>

typedef enum {
	EV_NONE = 0,
	EV_BTN_DOWN,     /* a = button bit (0..15, psxpad.h order) */
	EV_BTN_UP,       /* a = button bit */
	EV_NOTE_ON,      /* a = MIDI note, b = velocity 1..127, c = channel 0..15 */
	EV_NOTE_OFF,     /* a = MIDI note, c = channel */
	EV_CC,           /* a = controller, b = value, c = channel */
} WzeEventType;

typedef struct { uint8_t type, a, b, c; } WzeEvent;

void ev_push(uint8_t type, uint8_t a, uint8_t b, uint8_t c);
int  ev_pop(WzeEvent *e);          /* 1 = got one, 0 = queue empty */
int  ev_dropped(void);          /* events lost because the queue was full */
