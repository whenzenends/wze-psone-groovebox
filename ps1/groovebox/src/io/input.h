/* Controller input: reads port 1 AND port 2 (with hands-free boot the Pico is
 * controller 1 during boot, so the real pad lives in port 2), turns button changes
 * into events, and rebuilds the per-frame button state from the event queue. */
#pragma once
#include <stdint.h>

typedef struct { uint16_t down, pressed; int8_t lx, ly, rx, ry; int analog; } Input;

void  input_init(void);
/* Poll the pads, push button events, then drain the queue into this frame's state.
 * Note events found in the queue are handed to note_cb (may be NULL). */
Input input_frame(void (*note_cb)(int on, int note, int vel, int ch));   /* note 255 = all notes off */
int   input_any_pressed(void);          /* for the intro: polls and reports any new press */
int   input_port(void);                 /* 1 or 2: where a pad was last seen, 0 = none */
/* MIDI from WZE Link (controller 1 replies with ID 0x23). */
int      input_midi_link(void);             /* 1 while the Pico's MIDI replies are arriving */
uint32_t input_midi_last_ms(void);          /* sys_ms of the last MIDI event */
void     input_midi_inject(const uint8_t pkt[6]);   /* tests: pretend this packet arrived */
void     input_set_cc_cb(void (*cb)(int cc, int val, int ch));   /* MIDI control changes */
void     input_port1_raw(uint8_t now[8], uint8_t last_events[8]);   /* controller-1 reply bytes, for diagnostics */
/* Diagnostics: one port's raw state (port 0/1). type 0xff = none. */
uint16_t input_port_raw(int port, int *type, int8_t stick[4]);
