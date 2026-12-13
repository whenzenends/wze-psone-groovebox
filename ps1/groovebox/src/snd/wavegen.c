/* Generated waveforms (see wavegen.h). The ADPCM encoder tries all 5 prediction
 * filters and 13 shifts per 28-sample block and keeps the smallest error, so even
 * 4-bit data gives clean single-cycle waves. */
#include <stdint.h>
#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxspu.h>
#include <hwregs_c.h>

#include "snd/wavegen.h"
#include "data/shapes.h"          /* sin256[] */

#define SHORT_N   28
#define LONG_N    112
#define NOISE_N   (28 * 64)       /* 1792 samples, ~40 ms of noise, looped */
#define AMP       0x6000

static const int8_t filt[5][2] = { { 0, 0 }, { 60, 0 }, { 115, -52 }, { 98, -55 }, { 122, -60 } };

static uint32_t base_addr, end_addr;
static uint32_t wave_off[NUM_WAVES][2];         /* offsets: [0] short, [1] long */
static uint32_t noise_off;
static int      errors;

static int sn(uint32_t ph) { return sin256[(ph >> 8) & 255]; }           /* x4096, ph 0..65535 = one cycle */

/* additive saw / square / 25 % pulse with n harmonics (raw scale, normalised later) */
static int additive(int kind, int n, uint32_t ph) {
	int acc = 0;
	for (int k = 1; k <= n; k++) {
		if (kind == 1 && !(k & 1)) continue;                              /* square: odd harmonics */
		if (kind == 2) {                                                  /* pulse: sin(k*pi/4)/k * cos(k(x - pi/4)) */
			int c = sn((uint32_t) k * 8192u);
			acc += c * sn((uint32_t) k * (ph - 8192u) + 16384u) / 4096 * 64 / k;
		} else {
			acc += sn((uint32_t) k * ph) * 64 / k;
		}
	}
	return kind == 0 ? -acc : acc;
}

/* one waveform value, phase 0..65535 (any scale: each wave is normalised to AMP) */
static int wave_value(int w, uint32_t ph) {
	int s1 = sn(ph);                                                      /* x4096 */
	int tri = (ph < 32768) ? (int) ph * 2 - 32768 : 98303 - (int) ph * 2;   /* -32768..32767 */
	int saw = (int) ph - 32768;
	switch (w) {
	case WAVE_SINE:    return s1;
	case WAVE_TRI:     return tri;
	case WAVE_SAW:     return saw;
	case WAVE_SQUARE:  return ph < 32768 ? 1 : -1;
	case WAVE_PULSE25: return ph < 16384 ? 1 : -1;
	case WAVE_CHIME: {                                                    /* 25 % pulse x 0.5 + sine, as the intro's chime */
		int p = ph < 16384 ? 4096 : -4096;
		return p / 2 + s1; }
	case WAVE_SAW_SOFT:    return additive(0, 3, ph);
	case WAVE_SQUARE_SOFT: return additive(1, 5, ph);
	case WAVE_SAW_DARK:    return additive(0, 2, ph);
	case WAVE_SAW_MID:     return additive(0, 8, ph);
	case WAVE_SQR_DARK:    return additive(1, 3, ph);
	case WAVE_SQR_MID:     return additive(1, 15, ph);
	case WAVE_PULSE_DARK:  return additive(2, 3, ph);
	case WAVE_PULSE_MID:   return additive(2, 10, ph);
	case WAVE_PULSE12:     return ph < 8192 ? 1 : -1;                  /* 12.5 % pulse */
	case WAVE_NESTRI: {                                               /* 4-bit stepped triangle (NES) */
		int t = (ph < 32768) ? (int) (ph >> 11) : 31 - (int) ((ph - 32768) >> 11);   /* 0..15..0 */
		return t * 2 - 15; }
	}
	return 0;
}

int wavegen_tone(int wave, int tone) {
	static const uint8_t saw[4] = { WAVE_SAW_DARK, WAVE_SAW_SOFT, WAVE_SAW_MID, WAVE_SAW };
	static const uint8_t sqr[4] = { WAVE_SQR_DARK, WAVE_SQUARE_SOFT, WAVE_SQR_MID, WAVE_SQUARE };
	static const uint8_t pul[4] = { WAVE_PULSE_DARK, WAVE_PULSE_DARK, WAVE_PULSE_MID, WAVE_PULSE25 };
	if (tone < 0) tone = 0;
	if (tone > 3) tone = 3;
	switch (wave) {
	case WAVE_SAW:     return saw[tone];
	case WAVE_SQUARE:  return sqr[tone];
	case WAVE_PULSE25: return pul[tone];
	case WAVE_TRI:     return tone == 0 ? WAVE_SINE : WAVE_TRI;
	}
	return wave;
}

static int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

/* Encode 28 samples into one 16-byte ADPCM block. h1/h2 = decoder history in/out. */
static void encode_block(const int16_t *x, uint8_t *out, int *h1, int *h2, uint8_t flags) {
	int best_err = 0x7fffffff, best_f = 0, best_s = 0;
	for (int f = 0; f < 5; f++)
		for (int s = 0; s <= 12; s++) {
			int p1 = *h1, p2 = *h2, err = 0;
			for (int i = 0; i < 28 && err < best_err; i++) {
				int pred = (p1 * filt[f][0] + p2 * filt[f][1] + 32) >> 6;
				int d = x[i] - pred;
				int step = 1 << (12 - s);
				int n = (d >= 0 ? d + step / 2 : d - step / 2) / step;
				if (n > 7) n = 7;
				if (n < -8) n = -8;
				int y = clamp16(((n << 12) >> s) + pred);
				int e = x[i] - y;
				err += (e * e) >> 8;
				p2 = p1; p1 = y;
			}
			if (err < best_err) { best_err = err; best_f = f; best_s = s; }
		}
	out[0] = (uint8_t) ((best_f << 4) | best_s);
	out[1] = flags;
	int p1 = *h1, p2 = *h2;
	for (int i = 0; i < 28; i++) {
		int pred = (p1 * filt[best_f][0] + p2 * filt[best_f][1] + 32) >> 6;
		int d = x[i] - pred, step = 1 << (12 - best_s);
		int n = (d >= 0 ? d + step / 2 : d - step / 2) / step;
		if (n > 7) n = 7;
		if (n < -8) n = -8;
		int y = clamp16(((n << 12) >> best_s) + pred);
		p2 = p1; p1 = y;
		if (i & 1) out[2 + i / 2] |= (uint8_t) ((n & 15) << 4);
		else       out[2 + i / 2]  = (uint8_t) (n & 15);
	}
	*h1 = p1; *h2 = p2;
}

/* Encode a looped buffer of n samples (n multiple of 28). The decoder history at the
 * loop start is the end of the cycle, so encode twice: the second pass starts with
 * the history the first pass ended with. */
static void encode_loop(const int16_t *x, int n, uint8_t *out) {
	int h1 = x[n - 1], h2 = x[n - 2];
	for (int pass = 0; pass < 2; pass++) {
		int a = h1, b = h2;
		for (int k = 0; k < n / 28; k++) {
			uint8_t fl = 0;
			if (k == 0) fl |= 0x04;                     /* loop start */
			if (k == n / 28 - 1) fl |= 0x03;            /* loop end + repeat */
			encode_block(x + k * 28, out + k * 16, &a, &b, fl);
		}
		h1 = a; h2 = b;
	}
}

/* Everything is encoded into one buffer and sent in ONE transfer: small or back-to-back
 * sound-memory transfers corrupted blocks (found on 12 Dec: 9 bad blocks, notes 2 octaves high). */
#define TOTAL_BYTES (NUM_WAVES * (SHORT_N + LONG_N) / 28 * 16 + NOISE_N / 28 * 16)
#define BUF_BYTES   ((TOTAL_BYTES + 63) & ~63)
static uint8_t  buf[BUF_BYTES] __attribute__((aligned(4)));
static int16_t  pcm[NOISE_N];

static void dma_wait(void) { while (DMA_CHCR(DMA_SPU) & (1 << 24)) __asm__ volatile(""); }

void wavegen_init(uint32_t spu_base) {
	base_addr = (spu_base + 63) & ~63u;
	memset(buf, 0, sizeof(buf));
	uint32_t off = 0;
	for (int w = 0; w < NUM_WAVES; w++)
		for (int l = 0; l < 2; l++) {
			int n = l ? LONG_N : SHORT_N;
			static int32_t raw[LONG_N];
			int32_t peak = 1;
			for (int i = 0; i < n; i++) {
				raw[i] = wave_value(w, (uint32_t) (i * 65536 / n));
				int32_t a = raw[i] < 0 ? -raw[i] : raw[i];
				if (a > peak) peak = a;
			}
			int32_t scale = (AMP << 12) / peak;                     /* normalise to AMP, no 64-bit maths */
			for (int i = 0; i < n; i++) pcm[i] = (int16_t) ((raw[i] * scale) >> 12);
			encode_loop(pcm, n, buf + off);
			wave_off[w][l] = off;
			off += (uint32_t) (n / 28 * 16);
		}
	uint32_t r = 0x12345678;                            /* +/- noise (same loudness as the waves, like sfx.py's crunch) */
	for (int i = 0; i < NOISE_N; i++) { r = r * 1664525u + 1013904223u; pcm[i] = (int16_t) ((r >> 31) ? AMP : -AMP); }
	encode_loop(pcm, NOISE_N, buf + off);
	noise_off = off;
	off += NOISE_N / 28 * 16;

	dma_wait();
	SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
	SpuSetTransferStartAddr(base_addr);
	SpuWrite((const uint32_t *) buf, BUF_BYTES);
	dma_wait();
#ifdef AUTOTEST
	static uint8_t back[BUF_BYTES] __attribute__((aligned(4)));
	SpuSetTransferStartAddr(base_addr);
	SpuRead((uint32_t *) back, BUF_BYTES);
	dma_wait();
	for (uint32_t i = 0; i < off; i += 16) if (memcmp(back + i, buf + i, 16)) errors++;
#endif
	end_addr = base_addr + BUF_BYTES;
}

uint32_t wavegen_end(void) { return end_addr; }
int wavegen_errors(void) { return errors; }
uint32_t wavegen_noise_addr(void) { return base_addr + noise_off; }

uint32_t wavegen_addr(int wave, uint32_t hz_x8, uint16_t *pitch) {
	/* long loop up to 4 x 44100/112 = 1575 Hz (the chip's pitch limit is 4x) */
	int l = hz_x8 < 1575u * 8u;
	uint32_t n = l ? LONG_N : SHORT_N;
	uint32_t reg = (hz_x8 * n * 512u + 22050u) / 44100u;    /* = hz * n * 4096 / 44100; 4096 = 44.1 kHz */
	if (reg > 0x3fff) reg = 0x3fff;
	if (reg < 1) reg = 1;
	*pitch = (uint16_t) reg;
	return base_addr + wave_off[wave][l];
}
