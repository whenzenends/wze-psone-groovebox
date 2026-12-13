/* WZE Groovebox 1.0 drums (see drums.h): 8 drums rendered into sound RAM, one SPU voice each. */
#include <stdint.h>
#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxspu.h>
#include <hwregs_c.h>

#include "snd/drums.h"
#include "snd/drumgen.h"
#include "snd/spu.h"
#include "sys/irq.h"
#include "sys/clock.h"

const char *const drum_names[NDRUM]  = { "KICK", "SNARE", "CLAP", "CL.HAT", "OP.HAT", "TOM", "RIM", "COWBELL" };
const char *const drum_short[NDRUM]  = { "KICK", "SNAR", "CLAP", "CH", "OH", "TOM", "RIM", "COW" };

DrumSet  drum = { 0 };
volatile uint32_t drum_flash = 0;

#define DRUM_BASE  0x1100
#define SLOT_BYTES 25280                          /* 2 s at 22.05 kHz + the end block, 64-byte multiple */
#define MAX_N      44100
#define VOICE(d)   (12 + (d))

static int16_t pcm[MAX_N];
static int32_t work[MAX_N];
static uint8_t adpcm[SLOT_BYTES] __attribute__((aligned(4)));
static int32_t gain_q12[NDRUM];                  /* loudness before normalising, x4096 */
static uint8_t dirty = 0;                         /* drums to render again */
static uint8_t ready = 0;                         /* drums with a sound in RAM */

static void dma_wait(void) { while (DMA_CHCR(DMA_SPU) & (1 << 24)) __asm__ volatile(""); }

void drums_load_kit(int k) {
	if (k < 0) k = 0;
	if (k >= DRUM_NKITS) k = DRUM_NKITS - 1;
	const DrumKit *K = &drum_kits[k];
	drum.kit = (uint8_t) k; drum.engine = K->engine;
	for (int d = 0; d < NDRUM; d++) {
		drum.oct[d] = K->oct[d]; drum.tune[d] = K->tune[d]; drum.decay[d] = K->decay[d];
		drum.tone[d] = K->tone[d]; drum.lvl[d] = K->lvl[d];
	}
	dirty = 0xff;
}

void drums_changed(int d) { if (d < 0) dirty = 0xff; else dirty |= (uint8_t) (1u << d); }

/* Rendering runs a slice at a time from the main loop (a few ms per frame), so the screen and
 * the music never stop: render the samples -> encode to ADPCM -> upload. */
enum { R_IDLE, R_RENDER, R_ENCODE };
static int rstate = R_IDLE, rdrum = 0;
int  drums_busy(void) { return dirty != 0 || rstate != R_IDLE; }

static void upload(int d, int bytes) {
	bytes = (bytes + 63) & ~63;
	if (bytes > SLOT_BYTES) bytes = SLOT_BYTES;
	uint32_t sr = irq_save();
	ready &= (uint8_t) ~(1u << d);
	irq_restore(sr);
	spu_key_off(1u << VOICE(d));
	dma_wait();
	SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
	SpuSetTransferStartAddr(DRUM_BASE + d * SLOT_BYTES);
	SpuWrite((const uint32_t *) adpcm, bytes);
	dma_wait();
	sr = irq_save();
	gain_q12[d] = drumgen_peak() >> 3;
	ready |= (uint8_t) (1u << d);
	irq_restore(sr);
}

/* returns 1 while there is work left */
int drums_service(void) {
	uint32_t t0 = sys_ms;
	do {
		if (rstate == R_IDLE) {
			int d = 0;
			while (d < NDRUM && !(dirty & (1u << d))) d++;
			if (d == NDRUM) return 0;
			dirty &= (uint8_t) ~(1u << d);
			rdrum = d;
			DrumParams p = { drum.engine, drum.oct[d], drum.tune[d], drum.decay[d], drum.tone[d] };
			drumgen_begin(d, &p, pcm, work, MAX_N);
			rstate = R_RENDER;
		} else if (rstate == R_RENDER) {
			if (dirty & (1u << rdrum)) { rstate = R_IDLE; continue; }   /* changed again: start over */
			if (drumgen_step(128)) { drumgen_adpcm_begin(pcm, drumgen_length(), adpcm); rstate = R_ENCODE; }
		} else {
			if (dirty & (1u << rdrum)) { rstate = R_IDLE; continue; }
			int bytes = drumgen_adpcm_step(4);
			if (bytes) { upload(rdrum, bytes); rstate = R_IDLE; }
		}
	} while (sys_ms - t0 < 6);
	return 1;
}

void drums_init(void) {
	drum.level = 70; drum.send = 0;
	drums_load_kit(0);                                              /* rendered by drums_service(), one per frame */
}

/* vel 0..100 (hit 62, accent 100). Safe from the clock interrupt. */
void drum_trigger(int d, int vel) {
	if (d < 0 || d >= NDRUM || !(ready & (1u << d))) return;
	int ch = VOICE(d);
	int32_t vol = 0x3fff * 62 / 100 * drum.lvl[d] / 100 * drum.level / 100 * vel / 100;
	vol = vol * gain_q12[d] / 4096;
	if (vol > 0x3fff) vol = 0x3fff;
	uint32_t sr = irq_save();
	if (d == 3) spu_key_off(1u << VOICE(4));                        /* the closed hat chokes the open hat */
	spu_voice(ch, DRUM_BASE + d * SLOT_BYTES, 0x0800, vol, vol,
	          0x000f, (uint16_t) ((1 << 14) | (0x1f << 8) | 0x20 | 6), drum.send, 0);
	spu_pmod(ch, 0);
	spu_key_on(1u << ch);
	drum_flash |= 1u << d;
	irq_restore(sr);
}

void drums_all_off(void) { spu_key_off(0xffu << 12); }
