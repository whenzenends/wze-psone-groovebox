/* 2 kHz system clock (see clock.h). */
#include <stdint.h>
#include <psxapi.h>
#include <psxetc.h>
#include <hwregs_c.h>

#include "sys/clock.h"
#include "snd/spu.h"
#include "snd/synth.h"

#define TICK_HZ 2000
#ifndef F_CPU
#define F_CPU 33868800
#endif

volatile uint32_t sys_ms = 0;
void (*volatile seq_hook_1ms)(void) = 0;

static void timer_irq(void) {
	static int half = 0;
	if ((half ^= 1) == 0) {                   /* 1 ms jobs on every 2nd tick */
		sys_ms++;
		spu_tick_1ms();
		synth_tick_1ms();
		if (seq_hook_1ms) seq_hook_1ms();
	}
}

void clock_init(void) {
	EnterCriticalSection();
	TIMER_CTRL(2)   = 0x0258;                 /* CLK/8, IRQ on reload, repeat */
	TIMER_RELOAD(2) = (F_CPU / 8) / TICK_HZ;
	ChangeClearRCnt(2, 0);
	InterruptCallback(IRQ_TIMER2, &timer_irq);
	ExitCriticalSection();
}
