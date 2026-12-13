/* Desktop test: render every drum of every kit, encode, decode back, write WAVs + a report. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snd/drumgen.h"
#include "snd/drumkits.h"
static int16_t pcm[44100], dec[44100 + 64]; static int32_t work[44100]; static uint8_t adp[44100];
static const int K0[5] = { 0, 60, 115, 98, 122 }, K1[5] = { 0, 0, -52, -55, -60 };
static int decode(const uint8_t *a, int bytes, int16_t *o) {
	int s1 = 0, s2 = 0, n = 0;
	for (int b = 0; b < bytes; b += 16) {
		int sh = a[b] & 15, f = a[b] >> 4;
		for (int i = 0; i < 28; i++) {
			int nb = (a[b + 2 + i / 2] >> ((i & 1) * 4)) & 15;
			int v = (int16_t) (nb << 12) >> sh;
			v += (s1 * K0[f] + s2 * K1[f] + 32) >> 6;
			if (v > 32767) v = 32767; if (v < -32768) v = -32768;
			o[n++] = v; s2 = s1; s1 = v;
		}
		if (a[b + 1] & 1) break;
	}
	return n;
}
static void wav(const char *fn, int16_t *x, int n) {
	FILE *f = fopen(fn, "wb"); int sr = 22050, br = sr * 2, ds = n * 2, cs = 36 + ds;
	fwrite("RIFF", 1, 4, f); fwrite(&cs, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
	int v16 = 16; short one = 1, ba = 2, bits = 16; fwrite(&v16, 4, 1, f); fwrite(&one, 2, 1, f); fwrite(&one, 2, 1, f);
	fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
	fwrite("data", 1, 4, f); fwrite(&ds, 4, 1, f); fwrite(x, 2, n, f); fclose(f);
}
int main(int argc, char **argv) {
	const char *dir = argc > 1 ? argv[1] : "/tmp/dt";
	for (int k = 0; k < DRUM_NKITS; k++) for (int d = 0; d < 8; d++) {
		const DrumKit *K = &drum_kits[k];
		DrumParams p = { K->engine, K->oct[d], K->tune[d], K->decay[d], K->tone[d] };
		int peak, n = drumgen_render(d, &p, pcm, work, 44100, &peak);
		int bytes = drumgen_adpcm(pcm, n, adp);
		int m = decode(adp, bytes, dec);
		double e = 0, s = 0; for (int i = 0; i < n; i++) { double dd = dec[i] - pcm[i]; e += dd * dd; s += (double) pcm[i] * pcm[i]; }
		printf("%-7s %d n=%5d peak=%5d bytes=%5d snr=%.1fdB\n", K->name, d, n, peak, bytes, e > 0 ? 10 * __builtin_log10(s / e) : 99);
		char fn[256]; sprintf(fn, "%s/%s_%d.wav", dir, K->name, d); wav(fn, dec, m < n ? m : n);
	}
}
