/* Event queue (see events.h): a 64-entry ring buffer. */
#include <stdint.h>
#include <psxapi.h>

#include "io/events.h"

#define QSIZE 64                                   /* power of two */

static WzeEvent q[QSIZE];
static volatile uint32_t head = 0, tail = 0;       /* head = next write, tail = next read */
static volatile int dropped = 0;

static int in_irq(void) {
	uint32_t sr;
	__asm__ volatile("mfc0 %0, $12" : "=r"(sr));
	return !(sr & 1);                               /* interrupts off = IRQ or critical section */
}

void ev_push(uint8_t type, uint8_t a, uint8_t b, uint8_t c) {
	int lock = !in_irq();
	if (lock) EnterCriticalSection();
	if (head - tail >= QSIZE) dropped++;
	else {
		WzeEvent *e = &q[head & (QSIZE - 1)];
		e->type = type; e->a = a; e->b = b; e->c = c;
		head++;
	}
	if (lock) ExitCriticalSection();
}

int ev_pop(WzeEvent *e) {
	if (tail == head) return 0;
	*e = q[tail & (QSIZE - 1)];
	tail++;
	return 1;
}

int ev_dropped(void) { return dropped; }
