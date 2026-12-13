/* Interrupts off / back on around code shared with the 1 ms clock interrupt.
 * Safe to nest and to call from inside the interrupt (it only clears and restores IEc). */
#pragma once
#include <stdint.h>

static inline uint32_t irq_save(void) {
	uint32_t sr;
	__asm__ volatile("mfc0 %0, $12" : "=r"(sr));
	__asm__ volatile("mtc0 %0, $12\n\tnop\n\tnop" : : "r"(sr & ~1u));
	return sr;
}
static inline void irq_restore(uint32_t sr) {
	__asm__ volatile("mtc0 %0, $12\n\tnop\n\tnop" : : "r"(sr));
}
