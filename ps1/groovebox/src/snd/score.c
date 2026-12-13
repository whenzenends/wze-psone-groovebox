/* Score player (see score.h). Everything is integer maths: envelopes and pitch ramps
 * are recomputed every millisecond inside the timer interrupt and written to the voice
 * registers. Voices 0-22 are used while the intro runs (the Groovebox hasn't started). */
#include <stdint.h>
#include <psxapi.h>
#include <psxspu.h>
#include <hwregs_c.h>

#include "snd/score.h"
#include "snd/wavegen.h"
#include "snd/spu.h"
#include "sys/clock.h"
#include "data/intro_score.h"

#define NV        23                       /* voices 0-22 */
#define NOISE_EV  255
#define VOL_K     58                       /* level 255 x env 4096 -> ~0x3a00 (90 % of max) */

typedef struct { const ScoreEv *e; uint32_t start; uint16_t gain; uint8_t on, loop_long; } Voice;
static Voice voice[NV];
static volatile int running = 0;
static uint32_t t0;
static int cursor[4];
static const uint16_t echo_ms[4]   = { 0, 110, 230, 370 };
static const uint16_t echo_gain[4] = { 256, 77, 46, 26 };          /* 1, 0.30, 0.18, 0.10 */
static void (*prev_hook)(void);

/* e^-x, x in 1/256 units, result x4096 */
static int expneg(uint32_t x_q8) {
	uint32_t y = x_q8 * 369u >> 8;                                    /* x log2(e), still /256 */
	uint32_t n = y >> 8;
	return n > 15 ? 0 : exp2neg[y & 255] >> n;
}

static int envelope(const ScoreEv *e, uint32_t t) {                 /* 0..4096 */
	uint32_t d = e->dur ? e->dur : 1;
	switch (e->env) {
	case 0: {                                                         /* attack, then e^-4 over the length */
		int v = expneg(4u * t * 256u / d);
		return t < e->a ? v * (int) t / e->a : v; }
	case 1: {                                                         /* attack ramp, 150 ms release ramp */
		int v = t < e->a ? (int) (t * 4096u / e->a) : 4096;
		uint32_t left = d - t;
		return left < 150 ? v * (int) left / 150 : v; }
	case 2: { uint32_t q = t * 4096u / d; return (int) (q * q >> 12); }   /* rise q^2 */
	case 3: return (int) (t * 4096u / d);                                  /* rise q */
	case 4: return expneg((uint32_t) e->k * t * 256u / 10000u);           /* e^-(k/10) t */
	}
	return 0;
}

static uint32_t frequency(const ScoreEv *e, uint32_t t) {          /* Hz x 8 */
	uint32_t d = e->dur ? e->dur : 1;
	int f0 = e->f0, f1 = e->f1;
	switch (e->ramp) {
	case 1: return (uint32_t) (f0 + (f1 - f0) * (int) (t * 1024u / d) / 1024);
	case 2: { int q = (int) (t * 1024u / d); return (uint32_t) (f0 + (f1 - f0) * (q * q >> 10) / 1024); }
	case 3: return (uint32_t) (f1 + (f0 - f1) * expneg(30u * t * 256u / 1000u) / 4096);
	}
	return (uint32_t) f0;
}

static uint16_t pitch_for(uint32_t hz_x8, int loop_long) {
	uint32_t reg = (hz_x8 * (loop_long ? 112u : 28u) * 512u + 22050u) / 44100u;
	return (uint16_t) (reg > 0x3fff ? 0x3fff : reg < 1 ? 1 : reg);
}

/* Key-on/off bits are collected during the millisecond and written once at the end:
 * several writes to the key registers within one sound-chip sample overwrite each
 * other, which lost the boom (several notes start and end at 2.40 s). */
static uint32_t kon_mask, koff_mask;
static void key(int on, int ch) {
	if (on) { kon_mask |= 1u << ch; koff_mask &= ~(1u << ch); }
	else    { koff_mask |= 1u << ch; kon_mask &= ~(1u << ch); }
}
static void key_flush(void) {
	if (koff_mask) SpuSetKey(0, koff_mask);
	if (kon_mask)  SpuSetKey(1, kon_mask);
	kon_mask = koff_mask = 0;
}

static void start_note(const ScoreEv *e, uint16_t gain, uint32_t now) {
	int ch = -1;
	uint32_t oldest = 0xffffffff;
	for (int i = 0; i < NV; i++) {
		if (!voice[i].on) { ch = i; break; }
		if (voice[i].start < oldest) { oldest = voice[i].start; ch = i; }
	}
	Voice *v = &voice[ch];
	v->e = e; v->start = now; v->gain = gain; v->on = 1;
	uint32_t addr;
	uint16_t pitch;
	if (e->wave == NOISE_EV) { addr = wavegen_noise_addr(); pitch = 0x1000; v->loop_long = 0; }
	else {
		uint32_t fmax = e->f1 > e->f0 ? e->f1 : e->f0;             /* one loop length for the whole note */
		addr = wavegen_addr(e->wave, fmax, &pitch);
		v->loop_long = fmax < 1575u * 8u;
		pitch = pitch_for(e->f0, v->loop_long);
	}
	spu_gate(ch, 0);
	SPU_CH_FREQ(ch)  = pitch;
	SPU_CH_ADDR(ch)  = getSPUAddr(addr);
	SPU_CH_VOL_L(ch) = 0;
	SPU_CH_VOL_R(ch) = 0;
	SPU_CH_ADSR1(ch) = 0x00ff;                                      /* instant attack, full sustain */
	SPU_CH_ADSR2(ch) = 0x0006;                                      /* hold, quick release */
	uint16_t m = 1u << (ch & 15);
	volatile uint16_t *rv = ch < 16 ? &SPU_REVERB_ON1 : &SPU_REVERB_ON2;
	*rv = (e->flags & 2) ? (*rv | m) : (*rv & ~m);
	volatile uint16_t *nz = ch < 16 ? &SPU_NOISE_MODE1 : &SPU_NOISE_MODE2;
	*nz &= ~m;
	key(1, ch);
}

static void score_tick(void) {
	if (prev_hook) prev_hook();
	if (!running) return;
	uint32_t now = sys_ms - t0;
	for (int c = 0; c < 4; c++)
		while (cursor[c] < INTRO_SCORE_N && intro_score[cursor[c]].t + echo_ms[c] <= now) {
			const ScoreEv *e = &intro_score[cursor[c]++];
			if (c == 0 || (e->flags & 1)) start_note(e, echo_gain[c], now);
		}
	for (int ch = 0; ch < NV; ch++) {
		Voice *v = &voice[ch];
		if (!v->on) continue;
		uint32_t t = now - v->start;
		const ScoreEv *e = v->e;
		if (t >= e->dur) { v->on = 0; key(0, ch); SPU_CH_VOL_L(ch) = 0; SPU_CH_VOL_R(ch) = 0; continue; }
		int vol = e->level * envelope(e, t) / 4096 * v->gain / 256 * VOL_K;
		if (vol > 0x3fff) vol = 0x3fff;
		SPU_CH_VOL_L(ch) = (uint16_t) vol;
		SPU_CH_VOL_R(ch) = (uint16_t) vol;
		if (e->ramp && e->wave != NOISE_EV) {
			SPU_CH_FREQ(ch) = pitch_for(frequency(e, t), v->loop_long);
		}
	}
	key_flush();
}

void score_start(void) {
	EnterCriticalSection();
	for (int i = 0; i < NV; i++) voice[i].on = 0;
	for (int c = 0; c < 4; c++) cursor[c] = 0;
	t0 = sys_ms;
	if (seq_hook_1ms != score_tick) { prev_hook = seq_hook_1ms; seq_hook_1ms = score_tick; }
	running = 1;
	ExitCriticalSection();
}

void score_stop(void) {
	EnterCriticalSection();
	running = 0;
	for (int ch = 0; ch < NV; ch++)
		if (voice[ch].on) { voice[ch].on = 0; key(0, ch); SPU_CH_VOL_L(ch) = 0; SPU_CH_VOL_R(ch) = 0; }
	key_flush();
	if (seq_hook_1ms == score_tick) seq_hook_1ms = prev_hook;
	ExitCriticalSection();
}

int score_active_notes(void) {
	int n = 0;
	for (int ch = 0; ch < NV; ch++) n += voice[ch].on;
	return n;
}
