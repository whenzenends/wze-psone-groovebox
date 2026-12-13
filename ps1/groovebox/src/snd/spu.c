/* Lean SPU layer (see spu.h). Reverb code from the Groovebox 0.6 engine. */
#include <stdint.h>
#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxspu.h>
#include <hwregs_c.h>

#include "snd/spu.h"
#include "sys/irq.h"
#include "snd/wavegen.h"
#include "data/reverb_presets.h"

#define SPU_REVERB_REG(i) _MMIO16((IOBASE | 0x1dc0) + 2 * (i))
#define SPU_RAM_SIZE      0x80000
#define CTRL_REVERB       0x0080

static const char *const rv_names[] = {
	"OFF", "ROOM", "STUDIO S", "STUDIO M", "STUDIO L", "HALL", "HALF ECHO", "SPACE", "CHAOS", "DELAY"
};
_Static_assert(sizeof(rv_names) / sizeof(rv_names[0]) == NUM_REVERB_PRESETS, "reverb names");

static uint32_t io_buf[1024];                 /* 4 KB of zeros for clearing the reverb area */
static volatile int16_t gate_left[24];
static int16_t cur_regs[32];
static int     cur_preset = 0, wet_pct = 0, in_pct = 100, lfo_wet_unused = 0;
static int     fb_off = 0, wall_off = 0;
static const uint8_t in_trim[10] = { 100, 80, 80, 75, 70, 65, 55, 45, 45, 60 };
static int16_t in_reg(void) {
	int t = (cur_preset >= 0 && cur_preset < 10) ? in_trim[cur_preset] : 60;
	return (int16_t) (-(in_pct * t / 100 * 0x7fff / 100));
}

static void dma_wait(void) { while (DMA_CHCR(DMA_SPU) & (1 << 24)) __asm__ volatile(""); }

void spu_init(void) {
	SpuInit();
	wavegen_init(SPU_WAVE_BASE);
	SPU_CTRL = (SPU_CTRL & ~0x3f00) | (0x30 << 8);
	SPU_REVERB_ON1 = SPU_REVERB_ON2 = 0;
	SPU_FM_MODE1 = SPU_FM_MODE2 = 0;
	SPU_NOISE_MODE1 = SPU_NOISE_MODE2 = 0;
}

static void set_bit16(volatile uint16_t *lo, volatile uint16_t *hi, int ch, int on) {
	volatile uint16_t *r = ch < 16 ? lo : hi;
	uint16_t m = 1u << (ch & 15);
	*r = on ? (*r | m) : (*r & ~m);
}

/* Key-on and key-off are collected and sent to the chip once per millisecond, from the clock
 * interrupt. Two writes to the same key register within a sample overwrite each other: that was
 * the lost boom of 0.6 (key-on) and the note that kept ringing in 1.0 stage 1 (key-off). */
static volatile uint32_t on_mask = 0, off_mask = 0;
void spu_batch(int on) { (void) on; }
void spu_key_on(uint32_t mask) {
	uint32_t sr = irq_save();
	on_mask |= mask; off_mask &= ~mask;
	irq_restore(sr);
}
void spu_key_off(uint32_t mask) {
	uint32_t sr = irq_save();
	off_mask |= mask; on_mask &= ~mask;
	for (int ch = 0; ch < 24; ch++) if (mask & (1u << ch)) gate_left[ch] = 0;
	irq_restore(sr);
}
static void flush_keys(void) {
	uint32_t off = off_mask, on = on_mask;
	off_mask = on_mask = 0;
	if (off & 0xffff) SPU_KEY_OFF1 = (uint16_t) off;
	if (off >> 16)    SPU_KEY_OFF2 = (uint16_t) (off >> 16);
	if (on & 0xffff)  SPU_KEY_ON1 = (uint16_t) on;
	if (on >> 16)     SPU_KEY_ON2 = (uint16_t) (on >> 16);
}

void spu_voice(int ch, uint32_t addr, uint16_t pitch, int vol_l, int vol_r,
               uint16_t a1, uint16_t a2, int rev, int noise) {
	SPU_CH_FREQ(ch)  = pitch;
	SPU_CH_ADDR(ch)  = getSPUAddr(addr);
	SPU_CH_VOL_L(ch) = (uint16_t) vol_l;
	SPU_CH_VOL_R(ch) = (uint16_t) vol_r;
	SPU_CH_ADSR1(ch) = a1;
	SPU_CH_ADSR2(ch) = a2;
	set_bit16(&SPU_NOISE_MODE1, &SPU_NOISE_MODE2, ch, noise);
	set_bit16(&SPU_REVERB_ON1, &SPU_REVERB_ON2, ch, rev);
	gate_left[ch] = 0;
}

void spu_gate(int ch, int ms) { gate_left[ch] = (int16_t) ms; }
void spu_pmod(int ch, int on) { if (ch > 0) set_bit16(&SPU_FM_MODE1, &SPU_FM_MODE2, ch, on); }
void spu_noise_rate(int rate) {
	if (rate < 0) rate = 0;
	if (rate > 63) rate = 63;
	SPU_CTRL = (SPU_CTRL & ~0x3f00) | (rate << 8);
}
int spu_level(int ch) { return SPU_CH_ADSR_VOL(ch); }

void spu_tick_1ms(void) {
	uint32_t off = 0;
	for (int ch = 0; ch < 24; ch++)
		if (gate_left[ch] > 0 && --gate_left[ch] == 0) off |= 1u << ch;
	if (off) { off_mask |= off & ~on_mask; }
	flush_keys();
}

/* ------------------------------------------------------------------------ */
/* Reverb                                                                    */

static void wreg(int i, uint16_t v) { SPU_REVERB_REG(i) = v; SPU_REVERB_REG(i) = v; }

static int clamp16(int v) { return v > 0x7fff ? 0x7fff : (v < -0x7fff ? -0x7fff : v); }

static void apply_wet(void) {
	int v = cur_preset ? (wet_pct * 0x7fff / 100 + lfo_wet_unused) : 0;
	if (v < 0) v = 0;
	if (v > 0x7fff) v = 0x7fff;
	SPU_REVERB_VOL_L = v;
	SPU_REVERB_VOL_R = v;
}

static void apply_tweak(int lfo_fb, int lfo_wall) {
	if (!cur_preset) return;
	wreg(RV_vIIR,  (uint16_t) clamp16(cur_regs[RV_vIIR]  + fb_off * 0x400 + lfo_fb));
	wreg(RV_vWALL, (uint16_t) clamp16(cur_regs[RV_vWALL] + wall_off * 0x400 + lfo_wall));
}

void spu_reverb_preset(int idx) {
	const ReverbPreset *p = &reverb_presets[idx];
	SPU_CTRL &= ~CTRL_REVERB;
	SPU_REVERB_VOL_L = 0;
	SPU_REVERB_VOL_R = 0;
	cur_preset = idx;
	for (int i = 0; i < 32; i++) cur_regs[i] = (int16_t) p->regs[i];
	if (!idx) return;

	SPU_REVERB_ADDR = (SPU_RAM_SIZE - p->size) / 8;
	SPU_REVERB_ADDR = (SPU_RAM_SIZE - p->size) / 8;
	cur_regs[RV_vLIN] = cur_regs[RV_vRIN] = in_reg();
	for (int i = 0; i < 32; i++) wreg(i, (uint16_t) cur_regs[i]);
	apply_tweak(0, 0);

	uint32_t start = (SPU_RAM_SIZE - p->size) & ~63;      /* zero the work area */
	for (uint32_t a = start; a < SPU_RAM_SIZE; a += 4096) {
		uint32_t len = SPU_RAM_SIZE - a;
		if (len > 4096) len = 4096;
		SpuSetTransferStartAddr(a);
		SpuWrite(io_buf, len);
		dma_wait();
	}
	SPU_CTRL |= CTRL_REVERB;
	apply_wet();
}

void spu_reverb_levels(int wet, int in) {
	wet_pct = wet;
	if (in != in_pct) {
		in_pct = in;
		cur_regs[RV_vLIN] = cur_regs[RV_vRIN] = in_reg();
		if (cur_preset) { wreg(RV_vLIN, cur_regs[RV_vLIN]); wreg(RV_vRIN, cur_regs[RV_vRIN]); }
	}
	apply_wet();
}

/* Reverb Station: push the feedback-type gains (IIR, combs, wall, all-pass) from the
 * preset's values towards the maximum, keeping their signs. freeze = no new input and
 * near-maximum feedback, so the tail hangs. Written live, without clearing the buffer. */
static int push_gain(int base, int push, int freeze) {
	int mag = base < 0 ? -base : base, sign = base < 0 ? -1 : 1;
	if (!mag) return 0;
	int target = freeze ? 0x7f00 : mag + (0x7e00 - mag) * push / 100;
	if (target < mag) target = mag;
	return sign * target;
}

void spu_reverb_push(int push, int freeze) {
	static const uint8_t fb_regs[] = { RV_vIIR, RV_vCOMB1, RV_vCOMB2, RV_vCOMB3, RV_vCOMB4,
	                                   RV_vWALL, RV_vAPF1, RV_vAPF2 };
	if (!cur_preset) return;
	for (unsigned i = 0; i < sizeof(fb_regs); i++)
		wreg(fb_regs[i], (uint16_t) push_gain(cur_regs[fb_regs[i]], push, freeze));
	wreg(RV_vLIN, freeze ? 0 : (uint16_t) cur_regs[RV_vLIN]);
	wreg(RV_vRIN, freeze ? 0 : (uint16_t) cur_regs[RV_vRIN]);
}

void spu_reverb_tweak(int fb, int wall) { fb_off = fb; wall_off = wall; apply_tweak(0, 0); }
const char *spu_reverb_name(int idx) { return rv_names[idx]; }
int spu_reverb_count(void) { return NUM_REVERB_PRESETS; }

void spu_master(int vol) { SPU_MASTER_VOL_L = SPU_MASTER_VOL_R = vol * 0x3fff / 100; }

void spu_panic(void) {
	EnterCriticalSection();
	for (int ch = 0; ch < 24; ch++) gate_left[ch] = 0;
	SpuSetKey(0, 0xffffff);
	ExitCriticalSection();
	for (int ch = 0; ch < 24; ch++) { SPU_CH_VOL_L(ch) = 0; SPU_CH_VOL_R(ch) = 0; }
	spu_reverb_preset(cur_preset);             /* clears the reverb buffer */
}
