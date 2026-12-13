#ifndef __MIDI_IN_H__
#define __MIDI_IN_H__
/* WZE Link 0.2: serial MIDI in on GP1 (31250 baud, the standard MIDI rate).
 * Core 0 receives and parses (UART interrupt); core 1 takes events when the PS1 polls
 * controller 1. Only note on, note off and control change are kept (no clock/sysex). */
#include <stdint.h>
#include <stdbool.h>

void midi_in_init(void);
bool midi_in_pop(uint8_t ev[3]);        /* core 1: next event (status, data1, data2) */
uint32_t midi_in_count(void);           /* events received so far (for the LED) */
void midi_in_feed(const uint8_t *b, uint32_t n);   /* core 0: bytes from the USB host */

#endif
