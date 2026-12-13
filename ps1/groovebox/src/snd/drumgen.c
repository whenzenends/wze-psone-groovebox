/* Drum sounds for WZE Groovebox 1.0: the WZE-50 Studio's 8 synthesized drums (drums.h), ported to
 * whole-number maths (the PS1 has no FPU) and rendered once into a sample at 22.05 kHz.
 * Plain C, no PS1 headers: the same file is built on the desktop for tests (tools/drumtest.c).
 *
 * Numbers: samples Q15 (1.0 = 32768), envelopes Q24, decay factors Q16 (65536 = 1.0),
 * filter factors Q15. Filter factors were converted from the Studio's 48 kHz values so the
 * cut-offs stay the same: a22 = 1 - (1 - a48)^(48000/22050). */
#include <stdint.h>
#include <string.h>
#include "snd/drumgen.h"

#define SR       DRUMGEN_SR
#define Q24      (1 << 24)
#define FILT(y, x, c) ((y) += (int32_t) (((int64_t) ((x) - (y)) * (c)) >> 15))
#define DECAY(x, k)   ((x) = (int32_t) (((int64_t) (x) * (k)) >> 16))
#define MULQ15(a, b)  ((int32_t) (((int64_t) (a) * (b)) >> 15))
#define MULQ24(a, b)  ((int32_t) (((int64_t) (a) * (b)) >> 24))

static const int16_t sintab[257] = {
#include "data/sin256q15.h"
};

static inline int32_t sin_ph(uint32_t ph) {            /* full cycle = 2^32 -> Q15 */
	int i = ph >> 24, f = (ph >> 16) & 255;
	return sintab[i] + (((sintab[i + 1] - sintab[i]) * f) >> 8);
}

/* per-sample decay with time constant tau (in samples): exp(-1/tau) ~ 1 - 1/tau */
static int32_t k_tau(int32_t tau) {
	if (tau < 2) tau = 2;
	return 65536 - (65536 + tau / 2) / tau;
}
/* the same from a time in microseconds */
static int32_t k_us(int32_t us) { return k_tau(us / 100 * (SR / 50) / 200); }   /* no 64-bit division on the PS1 */

/* phase step for a frequency in Hz x 256 */
static inline uint32_t ph_inc(int32_t hz_q8) { return (uint32_t) (((int64_t) hz_q8 * 194783) >> 8); }   /* 2^32 / 22050 */

static uint32_t rng;
static inline int32_t white(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (int16_t) (rng >> 8); }

/* 1 - (1 - a)^(48000/22050) for a = 0, 0.1 .. 1.0 (Q15) */
static const int32_t conv22[11] = { 0, 6716, 12608, 17693, 21991, 25521, 28310, 30385, 31782, 32550, 32768 };
static int32_t conv(int32_t a_q15) {
	if (a_q15 <= 0) return 0;
	if (a_q15 >= 32768) return 32768;
	int i = a_q15 * 10 / 32768, f = a_q15 * 10 - i * 32768;    /* f in 0..32767 */
	return conv22[i] + (int32_t) (((int64_t) (conv22[i + 1] - conv22[i]) * f) >> 15);
}

/* ---- the renderer as a state machine, so the main loop can run it a slice at a time ---- */
typedef struct {
	int d, chip, n, max_n, peak, tone, done;
	int32_t tune, tlc, boost, k1, k2, hat_c;
	int32_t env, lp, hp, bp, tl, fl;
	uint32_t ph, ph2;
	uint16_t lfsr;
	int16_t *out; int32_t *work;
} Gen;
static Gen g;

void drumgen_begin(int d, const DrumParams *p, int16_t *out, int32_t *work, int max_n) {
	memset(&g, 0, sizeof g);
	g.d = d; g.chip = p->chip; g.out = out; g.work = work; g.max_n = max_n; g.peak = 1;
	int oc = p->oct;
	g.tune = 128 + p->tune * 256 / 100;                            /* (0.5 + T) x octave, Q8 */
	if (oc < 0) g.tune >>= 1; else if (oc > 0) g.tune <<= 1;
	const int32_t dec_q8 = 51 + p->decay * 410 / 100;            /* 0.2 .. 1.8 */
	g.tone = p->tone;
	if (g.tone < 50) { int t2 = g.tone * 2; g.tlc = conv(983 + 3179 * t2 / 100 * t2 / 100 * 10); }
	else { g.tlc = conv(4915); g.boost = (g.tone - 50) * 3 * 32768 / 100; }
#define TAU_US(base_ms) ((base_ms) * 1000 / 256 * dec_q8)
	switch (d) {
	case 0:  g.k1 = k_us(TAU_US(120)); g.k2 = k_us(1000000 / 28); break;
	case 1:  g.k1 = k_us(TAU_US(80));  g.k2 = k_us(50000); break;
	case 2:  g.k1 = k_us(TAU_US(90));  g.k2 = k_us(4000); break;
	case 3:  g.k1 = k_us(TAU_US(35)); break;
	case 4:  g.k1 = k_us(TAU_US(280)); break;
	case 5:  g.k1 = k_us(TAU_US(200)); g.k2 = k_us(1000000 / 12); break;
	case 6:  g.k1 = k_us(TAU_US(12)); break;
	default: g.k1 = k_us(TAU_US(120)); break;
	}
	int32_t hc = 16384 - (g.tune - 128) * 6554 / 256;
	if (hc < 1638) hc = 1638;
	if (hc > 29491) hc = 29491;
	g.hat_c = conv(hc);
	rng = 0x4A5B1234u + (uint32_t) d * 77u;
	g.lfsr = 0x4A5B;
	g.env = Q24; g.lp = Q24;
}

/* render up to `count` more samples; returns 1 when the sound is complete (normalised into out) */
int drumgen_step(int count) {
	if (g.done) return 1;
	const int click_n = 83, end_min = 919;
	const int32_t env_end = Q24 / 2000;
	const int d = g.d, chip = g.chip;
	int32_t env = g.env, lp = g.lp, hp = g.hp, bp = g.bp, tl = g.tl, fl = g.fl;
	uint32_t ph = g.ph, ph2 = g.ph2;
	const int32_t tune = g.tune, k1 = g.k1, k2 = g.k2;
	int n = g.n, end = n + count, fin = 0;
	if (end > g.max_n) end = g.max_n;
	for (; n < end; n++) {
		int32_t s = 0, nz;
		if (chip) {
			if ((n & 1) == 0) { uint16_t fb = (g.lfsr ^ (g.lfsr >> 1)) & 1; g.lfsr = (uint16_t) ((g.lfsr >> 1) | (fb << 14)); }
			nz = (g.lfsr & 1) ? 32767 : -32767;
		} else nz = white();
		switch (d) {
		case 0: {                                                   /* kick: falling sine + click */
			int32_t hz = (tune * (45 * 256 + (int32_t) (((int64_t) 110 * 256 * lp) >> 24))) >> 8;
			DECAY(lp, k2);
			ph += ph_inc(hz);
			int32_t body = chip ? ((ph >> 31) ? -26214 : 26214) : sin_ph(ph);
			s = MULQ24(body, env * 11 / 10);
			if (n < click_n) s += (click_n - n) * 158;              /* 0.4 x 32768 / 83 */
			DECAY(env, k1);
		} break;
		case 1: {                                                   /* snare: tone + noise */
			ph += ph_inc(185 * tune);
			int32_t t = MULQ24(sin_ph(ph), lp); DECAY(lp, k2);
			FILT(hp, nz, 15250); nz -= hp;
			s = ((t * 154 + MULQ24(nz, env) * 230) >> 8) * 205 >> 8;   /* (0.6 t + 0.9 n env) x 0.8 */
			DECAY(env, k1);
		} break;
		case 2: {                                                   /* clap: three bursts and a tail */
			FILT(fl, nz, 19940); FILT(hp, fl, 5440);
			int32_t b = fl - hp;
			if (n == 0 || n == 223 || n == 446) lp = Q24;
			int32_t e = lp; DECAY(lp, k2);
			if (n >= 446) { int32_t t = (env >> 4) * 11; if (t > e) e = t; DECAY(env, k1); }
			s = MULQ24(b, e) * 410 >> 8;
		} break;
		case 3: case 4: {                                           /* hats: high-passed noise */
			FILT(hp, nz, g.hat_c);
			s = MULQ24(nz - hp, env) >> 1;
			DECAY(env, k1);
		} break;
		case 5: {                                                   /* tom */
			int32_t hz = (tune * (110 * 256 + (int32_t) (((int64_t) 90 * 256 * lp) >> 24))) >> 8;
			DECAY(lp, k2);
			ph += ph_inc(hz);
			int32_t body = chip ? ((ph >> 31) ? -22938 : 22938) : sin_ph(ph);
			s = MULQ24(body, env) * 230 >> 8;
			DECAY(env, k1);
		} break;
		case 6: {                                                   /* rim: short tone + tick */
			ph += ph_inc(1700 * tune);
			s = MULQ24(((ph >> 31) ? -16384 : 16384) + (nz * 77 >> 8), env);
			DECAY(env, k1);
		} break;
		default: {                                                  /* cowbell: two squares */
			ph += ph_inc(540 * tune); ph2 += ph_inc(800 * tune);
			int32_t sq = ((ph >> 31) ? -32768 : 32768) + ((ph2 >> 31) ? -32768 : 32768);
			FILT(bp, sq, 17694);
			s = MULQ24(bp, env) * 90 >> 8;
			DECAY(env, k1);
		} break;
		}
		FILT(tl, s, g.tlc);
		s = g.tone < 50 ? tl : s + MULQ15(s - tl, g.boost);
		if (chip) s = ((s + 1024) >> 11) << 11;
		g.work[n] = s;
		int32_t a = s < 0 ? -s : s;
		if (a > g.peak) g.peak = a;
		if (n > end_min && env < env_end && (d != 2 || n > 446)) { n++; fin = 1; break; }
	}
	g.env = env; g.lp = lp; g.hp = hp; g.bp = bp; g.tl = tl; g.fl = fl; g.ph = ph; g.ph2 = ph2; g.n = n;
	if (!fin && n < g.max_n) return 0;
	if (!fin) {                                                     /* cut by the length limit: fade the last 50 ms */
		int fade = SR / 20;
		for (int i = 0; i < fade; i++) g.work[n - 1 - i] = (int32_t) (((int64_t) g.work[n - 1 - i] * (i * 65536 / fade)) >> 16);
	}
	int32_t sc = (int32_t) ((30146u << 15) / (uint32_t) g.peak);   /* normalise to ~92 % */
	for (int i = 0; i < n; i++) g.out[i] = (int16_t) (((int64_t) g.work[i] * sc) >> 15);
	g.done = 1;
	return 1;
}
int drumgen_length(void) { return g.n; }
int drumgen_peak(void) { return g.peak; }

int drumgen_render(int d, const DrumParams *p, int16_t *out, int32_t *work, int max_n, int *peak_out) {
	drumgen_begin(d, p, out, work, max_n);
	while (!drumgen_step(4096)) {}
	*peak_out = g.peak;
	return g.n;
}

/* ---- SPU ADPCM, one-shot: the closest of the 5 filters, tested for real (closed loop) ---- */
static const int8_t K0[5] = { 0, 60, 115, 98, 122 }, K1[5] = { 0, 0, -52, -55, -60 };

static int32_t enc_block(const int16_t *x, int f, int e, int32_t *s1, int32_t *s2, uint8_t *nib) {
	int32_t a = *s1, b = *s2, err = 0;
	int shift = 12 - e;
	for (int i = 0; i < 28; i++) {
		int32_t pred = (a * K0[f] + b * K1[f] + 32) >> 6;
		int32_t res = x[i] - pred;
		int32_t q = (res + (res >= 0 ? (1 << e) / 2 : -(1 << e) / 2)) >> e;
		if (q > 7) q = 7;
		if (q < -8) q = -8;
		int32_t dec = (int32_t) ((int16_t) (q << 12) >> shift) + pred;
		if (dec > 32767) dec = 32767;
		if (dec < -32768) dec = -32768;
		int32_t dd = dec - x[i];
		err += (dd * dd) >> 4;
		if (nib) nib[i] = (uint8_t) (q & 15);
		b = a; a = dec;
	}
	*s1 = a; *s2 = b;
	return err;
}

/* encoder, resumable: begin, then step a number of blocks at a time */
static struct { const int16_t *pcm; int n, nb, k; int32_t s1, s2; uint8_t *out; } E;

void drumgen_adpcm_begin(const int16_t *pcm, int n, uint8_t *out) {
	E.pcm = pcm; E.n = n; E.nb = (n + 27) / 28; E.k = 0; E.s1 = E.s2 = 0; E.out = out;
}

/* returns the total bytes when finished, 0 while there is more to do */
int drumgen_adpcm_step(int blocks) {
	int16_t blk[28];
	uint8_t nib[28];
	const int16_t *pcm = E.pcm;
	for (int left = blocks; left > 0 && E.k < E.nb; left--, E.k++) {
		int k = E.k;
		for (int i = 0; i < 28; i++) { int j = k * 28 + i; blk[i] = j < E.n ? pcm[j] : 0; }
		int bf = 0, be = 12;
		int32_t best = 0x7fffffff;
		for (int f = 0; f < 3; f++) {                               /* filters 3 and 4 seldom win on drums */
			int32_t a = k ? pcm[k * 28 - 1] : 0, b = k * 28 >= 2 ? pcm[k * 28 - 2] : 0, mx = 0;
			for (int i = 0; i < 28; i++) {
				int32_t r = blk[i] - ((a * K0[f] + b * K1[f] + 32) >> 6);
				if (r < 0) r = -r;
				if (r > mx) mx = r;
				b = a; a = blk[i];
			}
			int e = 0;
			while (e < 12 && (7 << e) < mx) e++;
			for (int t = e > 0 ? e - 1 : 0; t <= e && t <= 12; t++) {
				int32_t x1 = E.s1, x2 = E.s2;
				int32_t er = enc_block(blk, f, t, &x1, &x2, 0);
				if (er < best) { best = er; bf = f; be = t; }
			}
		}
		uint8_t *o = E.out + k * 16;
		enc_block(blk, bf, be, &E.s1, &E.s2, nib);
		o[0] = (uint8_t) ((12 - be) | (bf << 4));
		o[1] = 0;
		for (int i = 0; i < 14; i++) o[2 + i] = (uint8_t) (nib[2 * i] | (nib[2 * i + 1] << 4));
	}
	if (E.k < E.nb) return 0;
	uint8_t *o = E.out + E.nb * 16;                                 /* a silent block that ends the sound */
	for (int i = 0; i < 16; i++) o[i] = 0;
	o[1] = 1;
	return (E.nb + 1) * 16;
}

int drumgen_adpcm(const int16_t *pcm, int n, uint8_t *out) {
	drumgen_adpcm_begin(pcm, n, out);
	int r;
	while (!(r = drumgen_adpcm_step(256))) {}
	return r;
}
