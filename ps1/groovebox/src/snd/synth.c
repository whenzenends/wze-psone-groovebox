/* WZE Groovebox 1.0 synth (see synth.h). Studio sound -> PS1 sound chip:
 *   WAVES  square sine saw tri       TONE = brightness shades, DETUNE = 2nd voice, VIBRATO
 *   8-BIT  pulse12 pulse25 square nes-tri noise   VIBRATO, SWEEP (pitch drop at the start)
 *   FM     e.piano bell bass brass   the SPU's pitch modulation: the partner voice (sine at
 *          the patch's ratio, silent) modulates the main voice; its envelope = brightness.
 * Not on the PS1: RESO (no filter) and CRUNCH (no sample-rate reduction). */
#include <stdint.h>
#include <string.h>
#include <psxapi.h>
#include <hwregs_c.h>

#include "snd/synth.h"
#include "snd/spu.h"
#include "snd/wavegen.h"
#include "data/shapes.h"
#include "sys/clock.h"
#include "sys/irq.h"

const char *const eng_names[NUM_ENG] = { "WAVES", "8-BIT", "FM" };
const uint8_t eng_nvar[NUM_ENG] = { 4, 5, 4 };
const char *const var_names[NUM_ENG][5] = {
	{ "SQUARE", "SINE", "SAW", "TRIANGLE", "" },
	{ "PULSE 12", "PULSE 25", "SQUARE", "NES TRI", "NOISE" },
	{ "E.PIANO", "BELL", "BASS", "BRASS", "" } };
const char *const shape_names[NUM_ENG][4] = {
	{ "TONE", "RESO", "DETUNE", "VIBRATO" },
	{ "TONE", "VIBRATO", "SWEEP", "CRUNCH" },
	{ "TONE", "DEPTH", "BRIGHT", "DETUNE" } };
const uint8_t shape_ok[NUM_ENG][4] = { { 1, 0, 1, 1 }, { 1, 1, 1, 0 }, { 1, 1, 1, 1 } };

/* the Studio's ten presets, same numbers (white keys 3..19 with SHIFT) */
const PresetDef synth_presets[NUM_PRESETS] = {
	{ 2,  "SAW LEAD",   ENG_WAVES, 2, { 70, 30, 15, 10 }, {  2, 40, 70, 25 } },
	{ 4,  "SQUARE",     ENG_WAVES, 0, { 55, 20,  5,  0 }, {  1, 45, 75, 30 } },
	{ 6,  "SOFT SINE",  ENG_WAVES, 1, { 40, 10, 10, 15 }, { 35, 50, 80, 60 } },
	{ 7,  "TRI FLUTE",  ENG_WAVES, 3, { 50, 15,  5, 35 }, { 12, 40, 85, 35 } },
	{ 9,  "CHIP PULSE", ENG_8BIT,  0, { 60,  0,  0, 20 }, {  0, 30, 60, 15 } },
	{ 11, "CHIP SWEEP", ENG_8BIT,  1, { 60, 10, 60, 10 }, {  0, 35, 50, 20 } },
	{ 12, "NES BASS",   ENG_8BIT,  3, { 45,  0,  0,  0 }, {  0, 50, 80, 10 } },
	{ 14, "E.PIANO",    ENG_FM,    0, { 55, 40, 40, 10 }, {  1, 55, 40, 45 } },
	{ 16, "BELL",       ENG_FM,    1, { 60, 60, 60,  5 }, {  0, 70, 20, 70 } },
	{ 18, "FM BASS",    ENG_FM,    2, { 45, 50, 30,  0 }, {  0, 35, 60, 15 } } };
const uint8_t user_keys[NUM_USER] = { 1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25, 27, 29 };

Patch   synth_patch;
int8_t  synth_octave = 0;
uint8_t synth_hold = 0;
uint8_t synth_level = 80;
int     synth_preset_idx = 0;
uint8_t synth_changed = 0;
static Patch user_slot[NUM_USER];
static uint8_t user_used[NUM_USER];

/* FM patches: modulator ratio (semitones x 256), base decay, swell */
static const struct { int16_t ratio_q8; uint8_t decay; uint8_t swell; } fm_patch[4] = {
	{ 0, 6, 0 },          /* E.PIANO 1.0 */
	{ 5552, 11, 0 },      /* BELL    3.5 */
	{ -3072, 3, 0 },      /* BASS    0.5 */
	{ 0, 8, 1 } };        /* BRASS   1.0, brightness swells */

#define NV 6
typedef struct {
	uint8_t gate, longloop, noise, fm;
	uint8_t seq;                       /* 1 = started by the sequencer (live note-offs leave it alone) */
	int16_t note;                      /* id: the MIDI note it plays (after octave) */
	int32_t target_q8, cur_q8, sweep_q8, partner_q8;   /* semitones x 256 */
	int32_t vib_q8;                    /* vibrato depth */
	uint32_t age;
} Voice;
static Voice v[NV];
static uint32_t age_ctr, vib_phase;
static int32_t  glide_k = 65536;       /* per ms, x65536 (65536 = no glide) */
static uint8_t  live_down[128];        /* keys physically held (for HOLD) */
static int      live_count;
static uint32_t live_last_ms;          /* when a key was last let go */
static void chord_snapshot(void);

#define MAIN(i)    (2 * (i) + 1)
#define PARTNER(i) (2 * (i))

/* ---- pitch ---- */
static const uint16_t ratio12[13] = { 4096, 4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732, 8192 };

static uint32_t hz_x8(int32_t note_q8) {            /* MIDI note x 256 -> Hz x 8 */
	int32_t s = note_q8 - 60 * 256;
	int oct = 0;
	while (s < 0) { s += 3072; oct--; }
	while (s >= 3072) { s -= 3072; oct++; }
	int k = s >> 8, f = s & 255;
	uint32_t r = ratio12[k] + (((uint32_t) (ratio12[k + 1] - ratio12[k]) * f) >> 8);
	uint32_t hz = (2093u * r) >> 12;
	if (oct > 0) hz <<= (oct > 5 ? 5 : oct); else hz >>= (-oct > 8 ? 8 : -oct);
	return hz ? hz : 1;
}
static uint16_t reg_for(int32_t note_q8, int longloop) {
	uint32_t reg = (hz_x8(note_q8) * (longloop ? 112u : 28u) * 512u + 22050u) / 44100u;
	return (uint16_t) (reg > 0x3fff ? 0x3fff : reg < 1 ? 1 : reg);
}

/* ---- envelope: the Studio's 0..100 -> SPU ADSR ---- */
static void adsr_regs(int att, int dec, int sus, int rel, uint16_t *a1, uint16_t *a2) {
	int a = att * 31 / 100, d = dec * 15 / 100, s = sus * 15 / 100, r = rel * 31 / 100;
	*a1 = (uint16_t) ((a << 10) | (d << 4) | s);
	*a2 = (uint16_t) ((1 << 14) | (0x1f << 8) | (3 << 6) | 0x20 | r);   /* hold at sustain, exponential release */
}

void synth_settings_changed(void) {
	int g = synth_patch.glide;                                     /* tau 5..605 ms */
	glide_k = synth_patch.mono ? (int32_t) (65536 / (6 + 600 * g * g / 10000)) : 65536;
}

void synth_load_preset(int i) {
	const PresetDef *d = &synth_presets[i];
	Patch *p = &synth_patch;
	p->eng = d->eng; p->var = d->var;
	memcpy(p->sh, d->sh, 4);
	p->att = d->adsr[0]; p->dec = d->adsr[1]; p->sus = d->adsr[2]; p->rel = d->adsr[3];
	p->mono = 0; p->glide = 30; p->lvl = 80;
	strncpy(p->name, d->name, sizeof p->name - 1); p->name[sizeof p->name - 1] = 0;
	synth_preset_idx = i; synth_changed = 0;
	synth_settings_changed();
}
void synth_user_save(int k) { user_slot[k] = synth_patch; user_used[k] = 1; synth_changed = 0; }
int synth_user_load(int k) {
	if (!user_used[k]) return 0;
	synth_patch = user_slot[k]; synth_preset_idx = -1; synth_changed = 0; synth_settings_changed();
	return 1;
}
int synth_user_used(int k) { return user_used[k]; }

void synth_init(void) {
	memset(v, 0, sizeof v);
	synth_load_preset(0);
}

/* the wave for this patch at this pitch */
static uint32_t wave_addr(const Patch *p, int32_t note_q8, uint16_t *pitch, int *noise, int *longloop) {
	int w, tone = p->sh[0] * 4 / 101;
	*noise = 0;
	if (p->eng == ENG_WAVES) {
		static const uint8_t wv[4] = { WAVE_SQUARE, WAVE_SINE, WAVE_SAW, WAVE_TRI };
		w = wavegen_tone(wv[p->var & 3], tone);
	} else if (p->eng == ENG_8BIT) {
		switch (p->var) {
		case 0:  w = WAVE_PULSE12; break;
		case 1:  w = wavegen_tone(WAVE_PULSE25, tone); break;
		case 2:  w = wavegen_tone(WAVE_SQUARE, tone); break;
		case 3:  w = WAVE_NESTRI; break;
		default: *noise = 1; w = WAVE_SINE; break;
		}
	} else w = WAVE_SINE;
	uint32_t hz8 = hz_x8(note_q8);
	*longloop = hz8 < 1400u * 8u;
	uint32_t a = wavegen_addr(w, *longloop ? 8u : 20000u * 8u, pitch);   /* pick the loop length we decided */
	*pitch = reg_for(note_q8, *longloop);
	return a;
}

static int pick_voice(int note) {
	int best = -1;
	if (synth_patch.mono) return 0;
	for (int i = 0; i < NV; i++) if (v[i].gate && v[i].note == note) return i;          /* same note: retrigger */
	for (int i = 0; i < NV; i++) if (!v[i].gate && !spu_level(MAIN(i))) return i;     /* silent */
	uint32_t old = 0xffffffff;
	for (int i = 0; i < NV; i++) if (!v[i].gate && v[i].age < old) { old = v[i].age; best = i; }   /* releasing */
	if (best >= 0) return best;
	for (int i = 0; i < NV; i++) if (v[i].age < old) { old = v[i].age; best = i; }    /* oldest */
	return best;
}

static void start(int i, int note, int vel) {
	const Patch *p = &synth_patch;
	Voice *x = &v[i];
	int32_t q = note * 256;
	if (p->mono && x->gate && spu_level(MAIN(i))) {               /* MONO legato: glide, no new attack */
		x->note = (int16_t) note; x->target_q8 = q; x->age = ++age_ctr;
		return;
	}
	uint16_t pitch, a1, a2;
	int noise, longloop;
	uint32_t addr = wave_addr(p, q, &pitch, &noise, &longloop);
	adsr_regs(p->att, p->dec, p->sus, p->rel, &a1, &a2);
	int vol = 0x3fff * p->lvl / 100 * synth_level / 100 * 55 / 100 * (64 + vel / 2) / 128;

	x->gate = 1; x->note = (int16_t) note; x->age = ++age_ctr;
	x->target_q8 = x->cur_q8 = q; x->longloop = (uint8_t) longloop; x->noise = (uint8_t) noise;
	x->fm = p->eng == ENG_FM; x->sweep_q8 = 0; x->partner_q8 = 0; x->vib_q8 = 0;
	int detune = 0;
	if (p->eng == ENG_WAVES) {
		int s3 = p->sh[3]; x->vib_q8 = 154 * s3 * s3 / 10000;     /* up to 0.6 semitone */
		detune = p->sh[2] > 5;
		if (detune) x->partner_q8 = 88 * p->sh[2] * p->sh[2] / 10000 + 4;
	} else if (p->eng == ENG_8BIT) {
		int s1 = p->sh[1]; x->vib_q8 = 205 * s1 * s1 / 10000;     /* up to 0.8 semitone */
		x->sweep_q8 = p->sh[2] * 24 * 256 / 100;                   /* starts up to 2 octaves lower */
	} else {
		x->partner_q8 = fm_patch[p->var & 3].ratio_q8 + 44 * p->sh[3] / 100;
	}
	int m = MAIN(i), pr = PARTNER(i);
	uint32_t sr = irq_save();
	spu_key_off((1u << m) | (1u << pr));
	if (noise) spu_noise_rate(note * 63 / 108);
	spu_voice(m, addr, pitch, vol, vol, a1, a2, 1, noise);
	spu_pmod(m, x->fm);
	uint32_t on = 1u << m;
	if (detune) {
		uint16_t pp; int nz, ll;
		uint32_t a = wave_addr(p, q + x->partner_q8, &pp, &nz, &ll);
		spu_voice(pr, a, reg_for(q + x->partner_q8, ll), vol * 7 / 10, vol * 7 / 10, a1, a2, 1, 0);
		on |= 1u << pr;
	} else if (x->fm) {                                            /* silent modulator: its envelope = brightness */
		const int pi = p->var & 3;
		int md = fm_patch[pi].decay + p->sh[2] * 4 / 100;
		if (md > 15) md = 15;
		int ms = p->sh[1] * 15 / 100;
		uint16_t b1 = (uint16_t) (((fm_patch[pi].swell ? (p->att * 31 / 100 + 6) : 0) << 10) | (md << 4) | ms);
		uint32_t a = wavegen_addr(WAVE_SINE, 8, &pitch);
		spu_voice(pr, a, reg_for(q + x->partner_q8, 1), 0, 0, b1, a2, 0, 0);
		on |= 1u << pr;
	}
	spu_key_on(on);
	irq_restore(sr);
}

static void stop(int i) {
	v[i].gate = 0;
	spu_key_off((1u << MAIN(i)) | (1u << PARTNER(i)));
}

void synth_note(int on, int note, int vel) {
	int n = note + 12 * synth_octave;
	if (n < 0 || n > 127) return;
	uint32_t sr = irq_save();
	if (note >= 0 && note < 128) {
		if (on && !live_down[note]) { live_down[note] = 1; live_count++; chord_snapshot(); }
		if (!on && live_down[note]) { live_down[note] = 0; live_count--; }
		live_last_ms = sys_ms;
	}
	if (on) {
		if (synth_hold && live_count == 1)                       /* HOLD: a new chord lets go of the old one */
			for (int i = 0; i < NV; i++) if (v[i].gate && !v[i].seq) stop(i);
		int i = pick_voice(n);
		start(i, n, vel);
		v[i].seq = 0;
	} else if (!synth_hold) {
		for (int i = 0; i < NV; i++) if (v[i].gate && !v[i].seq && v[i].note == n) stop(i);
	}
	irq_restore(sr);
}

/* sequencer notes (from the clock interrupt): the note as it will sound, octave included by the caller */
int synth_seq_on(int note, int vel) {
	if (note < 0 || note > 127) return -1;
	uint32_t sr = irq_save();
	int i = pick_voice(note);
	start(i, note, vel);
	v[i].seq = 1;
	int id = (int) ((v[i].age << 4) | (uint32_t) i);
	irq_restore(sr);
	return id;
}
void synth_seq_off(int id) {
	if (id < 0) return;
	uint32_t sr = irq_save();
	int i = id & 15;
	if (i < NV && v[i].gate && v[i].seq && ((v[i].age << 4) | (uint32_t) i) == (uint32_t) id) stop(i);
	irq_restore(sr);
}

/* one grain of the FX cloud on voice ch (20..23): the current sound, no partner voice */
void synth_grain(int ch, int note, int vel, int pan, int atk, int len_ms) {
	const Patch *p = &synth_patch;
	if (note < 12) note = 12;
	if (note > 108) note = 108;
	uint16_t pitch, a1, a2;
	int noise, longloop;
	uint32_t addr = wave_addr(p, note * 256, &pitch, &noise, &longloop);
	if (noise) { addr = wave_addr(&(Patch) { .eng = ENG_WAVES, .var = 1 }, note * 256, &pitch, &noise, &longloop); noise = 0; }
	int d = 8 + atk / 20; if (d > 15) d = 15;
	a1 = (uint16_t) (((atk * 31 / 100) << 10) | (d << 4) | 10);
	a2 = (uint16_t) ((1 << 14) | (0x1d << 8) | 0x20 | 18);
	int vol = 0x3fff * synth_level / 100 * 45 / 100 * vel / 100;
	int vl = vol * (8 - pan) / 8, vr = vol * (8 + pan) / 8;
	if (vl > 0x3fff) vl = 0x3fff;
	if (vr > 0x3fff) vr = 0x3fff;
	uint32_t sr = irq_save();
	spu_key_off(1u << ch);
	spu_voice(ch, addr, pitch, vl, vr, a1, a2, 1, 0);
	spu_pmod(ch, 0);
	spu_key_on(1u << ch);
	spu_gate(ch, len_ms);
	irq_restore(sr);
}

/* notes held on the keyboard now (or the last chord), for the FX cloud */
/* the chord as it stood at the last key-down (so letting go one key at a time keeps it) */
static int8_t chord_last[6] = { 60, 63, 67, 70, 74, 79 };
static int    chord_n = 6;
static void chord_snapshot(void) {
	int n = 0;
	for (int k = 0; k < 128 && n < 6; k++) if (live_down[k]) chord_last[n++] = (int8_t) (k + 12 * synth_octave);
	if (n) chord_n = n;
}
/* notes held on the keyboard now (or the last chord), for the FX cloud */
int synth_held_notes(int8_t *out, int max) {
	int n = 0;
	for (int k = 0; k < 128 && n < max; k++) if (live_down[k]) out[n++] = (int8_t) (k + 12 * synth_octave);
	if (n) return n;
	for (int k = 0; k < chord_n && k < max; k++) out[k] = chord_last[k];
	return chord_n < max ? chord_n : max;
}

int synth_keys_held(void) { return live_count; }
uint32_t synth_keys_last_ms(void) { return live_last_ms; }

void synth_all_off(void) {
	uint32_t sr = irq_save();
	for (int i = 0; i < NV; i++) stop(i);
	memset(live_down, 0, sizeof live_down); live_count = 0;
	irq_restore(sr);
}

void synth_tick_1ms(void) {
	vib_phase += 360;                                              /* 5.5 Hz */
	int lfo = sin256[(vib_phase >> 8) & 255];                      /* x4096 */
	for (int i = 0; i < NV; i++) {
		Voice *x = &v[i];
		if (!x->gate && !spu_level(MAIN(i))) continue;
		if (x->noise) continue;
		x->cur_q8 += (int32_t) (((int64_t) (x->target_q8 - x->cur_q8) * glide_k) >> 16);
		if (x->sweep_q8) x->sweep_q8 = x->sweep_q8 * 230 / 256;
		int32_t q = x->cur_q8 + x->vib_q8 * lfo / 4096 - x->sweep_q8;
		SPU_CH_FREQ(MAIN(i)) = reg_for(q, x->longloop);
		if (x->partner_q8 || x->fm) SPU_CH_FREQ(PARTNER(i)) = reg_for(q + x->partner_q8, x->fm ? 1 : x->longloop);
	}
}

int synth_active(void) {
	int n = 0;
	for (int i = 0; i < NV; i++) if (v[i].gate || spu_level(MAIN(i))) n++;
	return n;
}
int synth_env_now(void) {
	int best = -1; uint32_t a = 0;
	for (int i = 0; i < NV; i++) if (v[i].gate && v[i].age >= a) { a = v[i].age; best = i; }
	return best < 0 ? 0 : spu_level(MAIN(best));
}
int synth_note_held(int note) {
	for (int i = 0; i < NV; i++) if (v[i].gate && v[i].note == note) return 1;
	return 0;
}
