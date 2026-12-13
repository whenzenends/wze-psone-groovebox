/* 2 kHz system clock (timer 2 interrupt): sys_ms, and the 1 ms jobs (sound engine,
 * intro score). The sequencer (stage 3) will run its steps from here too. */
#pragma once
#include <stdint.h>

extern volatile uint32_t sys_ms;              /* milliseconds since clock_init() */
void clock_init(void);

/* Optional extra callback, once per millisecond inside the interrupt (the intro score). */
extern void (*volatile seq_hook_1ms)(void);
