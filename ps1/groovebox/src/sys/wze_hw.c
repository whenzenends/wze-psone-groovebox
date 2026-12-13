/* WZE start-up settings: puts the PSone in a known, quiet state for the Groovebox.
 *   1. CD drive: motor stopped (quieter, cooler, less power).
 *   2. CD audio and external audio switched off in the sound chip (lower hiss on the line out).
 *   3. Interrupts we don't use switched off (steadier sequencer timing).
 * Called once at start-up, after the SDK has set up graphics, sound, timer and pad. */
#include <stdint.h>
#include <psxapi.h>
#include <psxetc.h>
#include <hwregs_c.h>

#include "sys/wze_hw.h"

#define CD_TIMEOUT 400000

static int cd_wait_irq(void) {
	CD_STAT = 1;                                        /* index 1: interrupt flags */
	for (int i = 0; i < CD_TIMEOUT; i++) {
		int f = CD_IRQ & 7;
		if (f) return f;
	}
	return 0;
}

static void cd_ack(void) {
	CD_STAT = 1;
	CD_IRQ  = 0x1f;                                     /* acknowledge all CD interrupts */
	CD_IRQ  = 0x40;                                     /* clear the parameter buffer */
	CD_STAT = 0;
	for (int i = 0; i < 16 && (CD_STAT & 0x20); i++) (void) CD_CMD;   /* drain leftover response bytes */
}

static void cd_stop(void) {
	CD_STAT = 0;
	for (int i = 0; i < CD_TIMEOUT && (CD_STAT & 0x80); i++) ;   /* wait while busy */
	cd_ack();
	CD_STAT = 0;
	CD_CMD  = 0x08;                                     /* Stop: motor off */
	if (cd_wait_irq()) { cd_ack(); if (cd_wait_irq()) cd_ack(); }  /* first + second response */
}

static void cd_audio_off(void) {
	/* CD -> sound chip volume matrix to 0, XA audio muted, then apply */
	CD_STAT = 2; CD_DATA = 0; CD_IRQ = 0;               /* L->L, L->R */
	CD_STAT = 3; CD_CMD  = 0; CD_DATA = 0;              /* R->R, R->L */
	CD_IRQ  = 0x21;                                     /* mute XA + apply volumes */
	CD_STAT = 0;

	SPU_CTRL     &= ~0x0003;                            /* CD audio and external audio inputs off */
	SPU_CD_VOL_L  = 0;
	SPU_CD_VOL_R  = 0;
	SPU_EXT_VOL_L = 0;
	SPU_EXT_VOL_R = 0;
}

void wze_hw_init(void) {
	EnterCriticalSection();
	cd_stop();
	cd_audio_off();
	/* keep only: VBlank, GPU, DMA (graphics + sound uploads), timer 2 (sequencer),
	   SIO0 (controller / memory-card bus). Off: CD, timers 0/1, SIO1, SPU, PIO. */
	IRQ_MASK &= (1 << IRQ_VBLANK) | (1 << IRQ_GPU) | (1 << IRQ_DMA) |
	            (1 << IRQ_TIMER2) | (1 << IRQ_SIO0);
	IRQ_STAT  = ~(1 << IRQ_CD);                         /* clear a pending CD interrupt */
	ExitCriticalSection();
}
