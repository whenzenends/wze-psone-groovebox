/* WZE Groovebox sequencer (see seq.h): the WZE-50 Studio's seq.h on the 1 ms clock interrupt.
 * 1.2: DRUM (8 x 32) + three synth tracks (32 steps x 3 notes each) + the looper, one clock. */
#include <stdint.h>
#include <string.h>

#include "seq/seq.h"
#include "snd/synth.h"
#include "snd/drums.h"
#include "sys/clock.h"
#include "sys/irq.h"
#include "fx/cloud.h"

const char *const seq_mode_names[SM_COUNT] = { "FORWARD", "BACKWARD", "PINGPONG", "RANDOM", "DRUNK", "SHUFFLE", "STRIDE", "CONVERGE", "STUTTER", "ROTATE" };
const char *const seq_mode_amt[SM_COUNT]   = { "AMOUNT", "AMOUNT", "AMOUNT", "CHANCE", "RANGE", "AMOUNT", "JUMP", "AMOUNT", "REPEAT", "SHIFT" };
const char *const scale_names[NSCALE] = { "CHROMATIC", "MAJOR", "MINOR", "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYD", "HARM MIN", "PENTA MAJ", "PENTA MIN", "BLUES", "WHOLE", "HIRAJOSHI" };
const uint16_t scale_mask[NSCALE] = { 0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x5AB, 0xAD5, 0x6B5, 0x9AD, 0x295, 0x4A9, 0x4E9, 0x555, 0x18D };
const char *const root_names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const char *const drift_names[DR_COUNT] = { "OFF", "5TH UP", "4TH UP", "STEP UP", "STEP DN", "RANDOM" };
const char *const every_names[4] = { "1 LOOP", "2 LOOPS", "4 LOOPS", "8 LOOPS" };

SeqParams sp = { .bpm = 110, .swing = 0, .root = 0, .scale = 0, .drift = DR_OFF, .every = 1,
                 .drum_mode = SM_FORWARD, .drum_amt = 50, .drum_chance = 100, .drum_len = 16, .mute_d = 0,
                 .rnd = 40, .metronome = 0 };
TrackSeq ts[NSYN] = { { 16, 0, 0, SM_FORWARD, 50 }, { 16, 0, 0, SM_FORWARD, 50 }, { 16, 0, 0, SM_FORWARD, 50 } };
const char *const track_names[NTRACK] = { "DRUM", "BASS", "CHORDS", "LEAD" };
int cur_track = TR_LEAD;
int8_t  sq[NSYN][SEQ_STEPS][SEQ_POLY];
uint8_t sq_len[NSYN][SEQ_STEPS][SEQ_POLY];
uint8_t dpat[NDRUM][SEQ_STEPS];
uint8_t scomp[NTRACK][SEQ_STEPS][2];

volatile uint8_t seq_run = 0, drum_run = 0, playing = 0;
volatile uint8_t rec_on = 0, drec_on = 0;
volatile int     synth_step[NSYN] = { -1, -1, -1 }, drum_step = -1;
volatile int     root_drift = 0;
int     seq_cursor = 0;
int     seq_sect = -1;
uint8_t loop_page = 0;                  /* the SEQ LOOP page is open (step recording off there) */                  /* the screen's section (2 SEQ, 3 DRUM: what plain keys do) */
uint8_t drum_keys_steps = 0;            /* DRUM: keys = steps of the selected drum */
int     drum_sel = 0;
int     entry_len = 1;                  /* step entry: length of the chord being held */
volatile uint8_t entry_held = 0;

static volatile uint32_t tick = 0;
static int32_t phase_us = 0;
static uint8_t gate_done = 0;

/* ---- helpers ---- */
static uint32_t rng = 0x9E3779B9;
static inline uint32_t rnd32(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static inline int rnd_pct(void) { return (int) (rnd32() % 100); }

/* clear the selected synth track's pattern */
void seq_clear(void)  { uint32_t s = irq_save(); memset(sq[synth_trk], -1, sizeof sq[0]); memset(sq_len[synth_trk], 1, sizeof sq_len[0]); irq_restore(s); }
void drum_clear(void) { uint32_t s = irq_save(); memset(dpat, 0, sizeof dpat); irq_restore(s); }

static int add_note(int t, int step, int8_t note, uint8_t len) {
	int8_t *st = sq[t][step]; uint8_t *ln = sq_len[t][step];
	if (t == TB_CHORD) { st[0] = note; ln[0] = len; st[1] = st[2] = -1; return 0; }   /* one chord per step */
	for (int i = 0; i < SEQ_POLY; i++) if (st[i] == note) { ln[i] = len; return i; }
	for (int i = 0; i < SEQ_POLY; i++) if (st[i] < 0) { st[i] = note; ln[i] = len; return i; }
	st[0] = st[1]; st[1] = st[2]; st[2] = note;
	ln[0] = ln[1]; ln[1] = ln[2]; ln[2] = len;
	return 2;
}

/* ---- notes that are sounding (from the sequencer or the looper): one entry per key, which on
 * the CHORDS track is three notes. SEQ notes hold for their length; LOOP notes until note-off. ---- */
enum { SRC_SEQ, SRC_LOOP };
#define NHELD 16
typedef struct { int8_t src, trk; int16_t root; uint8_t left, n; int id[3]; } Held;
static Held held[NHELD];
static void held_stop(Held *h) { for (int i = 0; i < h->n; i++) synth_seq_off(h->id[i]); h->trk = -1; }
static void held_off_all(int src, int trk) {       /* trk < 0: every track */
	for (int k = 0; k < NHELD; k++) if (held[k].trk >= 0 && held[k].src == src && (trk < 0 || held[k].trk == trk)) held_stop(&held[k]);
}
static void held_off(int src, int trk, int root) {
	for (int k = 0; k < NHELD; k++) if (held[k].trk == trk && held[k].src == src && held[k].root == root) held_stop(&held[k]);
}
static void held_on(int src, int trk, int root, int len) {
	held_off(src, trk, root);
	int j = -1;
	for (int k = 0; k < NHELD; k++) if (held[k].trk < 0) { j = k; break; }
	if (j < 0) { j = 0; for (int k = 1; k < NHELD; k++) if (held[k].left < held[j].left) j = k; held_stop(&held[j]); }
	Held *h = &held[j];
	int8_t nt[3];
	h->n = (uint8_t) synth_trk_notes(trk, root, nt);
	for (int i = 0; i < h->n; i++) h->id[i] = synth_seq_on_t(trk, nt[i], 100);
	h->src = (int8_t) src; h->trk = (int8_t) trk; h->root = (int16_t) root; h->left = (uint8_t) len;
}
static void seq_notes_off(void) { held_off_all(SRC_SEQ, -1); }
static void seq_gate(void) { for (int k = 0; k < NHELD; k++) if (held[k].trk >= 0 && held[k].src == SRC_SEQ && held[k].left <= 1) held_stop(&held[k]); }

/* ---- the step order (MODE) ---- */
typedef struct { uint32_t rng; int8_t perm[SEQ_STEPS]; int perm_at, mode, len; } Walker;
static Walker seq_walk[NSYN] = { { 0x2545F491, { 0 }, SEQ_STEPS, -1, -1 }, { 0x3A9E1C57, { 0 }, SEQ_STEPS, -1, -1 }, { 0x51F00D2B, { 0 }, SEQ_STEPS, -1, -1 } },
              drum_walk = { 0x1234567, { 0 }, SEQ_STEPS, -1, -1 };
static inline uint32_t walk_rand(Walker *w) { w->rng ^= w->rng << 13; w->rng ^= w->rng >> 17; w->rng ^= w->rng << 5; return w->rng; }
static int step_for(Walker *w, uint32_t t, int prev, int mode, int amt, int L) {
	if (L < 1) L = 1;
	prev = ((prev % L) + L) % L;
	if (mode != w->mode || L != w->len) { w->mode = mode; w->len = L; w->perm_at = L; }
	switch (mode) {
	case SM_BACKWARD: return L - 1 - (int) (t % L);
	case SM_PINGPONG: { if (L < 2) return 0; int p = (int) (t % (uint32_t) (2 * L - 2)); return p < L ? p : 2 * L - 2 - p; }
	case SM_RANDOM:   return (int) (walk_rand(w) % 100) < amt ? (int) (walk_rand(w) % L) : (prev + 1) % L;
	case SM_DRUNK:    { int r = 1 + amt * 4 / 101; int d = (int) (walk_rand(w) % (uint32_t) (2 * r + 1)) - r; if (!d) d = 1; return ((prev + d) % L + L) % L; }
	case SM_SHUFFLE:
		if (w->perm_at >= L) {
			for (int i = 0; i < L; i++) w->perm[i] = (int8_t) i;
			for (int i = L - 1; i > 0; i--) { int j = (int) (walk_rand(w) % (uint32_t) (i + 1)); int8_t x = w->perm[i]; w->perm[i] = w->perm[j]; w->perm[j] = x; }
			w->perm_at = 0;
		}
		return w->perm[w->perm_at++];
	case SM_STRIDE: {
		int k = 2 + amt * 6 / 101, g = L, b = k % L;
		while (b) { int r = g % b; g = b; b = r; }
		int cyc = L / g, i = (int) (t % L);
		return ((i % cyc) * k + i / cyc) % L; }
	case SM_CONVERGE: { int i = (int) (t % L); return (i & 1) ? L - 1 - i / 2 : i / 2; }
	case SM_STUTTER:  return (int) (walk_rand(w) % 1000) < amt * 7 ? prev : (prev + 1) % L;
	case SM_ROTATE:   return (int) ((t % L + (t / L) * (uint32_t) (1 + amt * 4 / 101)) % L);
	default:          return (int) (t % L);
	}
}
/* the next few loops of a step order, for the screen (its own walker: no effect on playback) */
int seq_preview(int mode, int amt, int L, int8_t *out, int n) {
	static Walker w;
	w.rng = 0x2545F491; w.mode = -1; w.len = -1; w.perm_at = SEQ_STEPS;
	int prev = -1;
	for (int t = 0; t < n; t++) { prev = step_for(&w, (uint32_t) t, prev, mode, amt, L); out[t] = (int8_t) prev; }
	return n;
}

static int seq_next[NSYN], drum_next = 0;
static uint8_t seq_fresh = 1, drum_fresh = 1;
static uint32_t seq_loop_ticks = 0;

/* ---- SCALE ---- */
int seq_play_root(void) { return (sp.root + root_drift) % 12; }
static int scale_note(int n) {
	int root = seq_play_root(), shift = root <= 6 ? root : root - 12;
	n += shift;
	uint16_t m = scale_mask[sp.scale];
	if (m == 0xFFF) return n;
	for (int d = 0; d < 7; d++) {
		if (m & (1u << (((n - d - root) % 12 + 12) % 12))) return n - d;
		if (m & (1u << (((n + d - root) % 12 + 12) % 12))) return n + d;
	}
	return n;
}
static void drift_root(void) {
	uint16_t m = scale_mask[sp.scale];
	int r = root_drift;
	switch (sp.drift) {
	case DR_FIFTH:  r += 7; break;
	case DR_FOURTH: r += 5; break;
	case DR_UP:     do r++; while (!(m & (1u << (r % 12)))); break;
	case DR_DOWN:   do r += 11; while (!(m & (1u << (r % 12)))); break;
	case DR_RANDOM: { int was = r % 12; do r = (int) (rnd32() % 12); while (r == was || !(m & (1u << r))); } break;
	default: r = 0;
	}
	root_drift = r % 12;
}

/* ---- one 16th ---- */
static void play_tick(uint32_t t) {
	int dl = sp.drum_len;
	if (seq_run) {
		int bl = ts[TB_BASS].len;                              /* root DRIFT follows the bass track's loop */
		if (seq_fresh) {
			seq_fresh = 0; root_drift = 0; seq_loop_ticks = t % (uint32_t) bl;
			for (int k = 0; k < NSYN; k++)
				seq_next[k] = step_for(&seq_walk[k], t, (int) (t % (uint32_t) ts[k].len) - 1, ts[k].mode, ts[k].amt, ts[k].len);
		}
		if (sp.drift == DR_OFF) root_drift = 0;
		else if (seq_loop_ticks && seq_loop_ticks % (uint32_t) (bl << sp.every) == 0) drift_root();
		seq_loop_ticks++;
		for (int k = 0; k < NHELD; k++) if (held[k].trk >= 0 && held[k].src == SRC_SEQ && held[k].left > 1) held[k].left--;
		for (int k = 0; k < NSYN; k++) {
			const TrackSeq *q = &ts[k];
			int sl = q->len, s = seq_next[k] % sl;
			seq_next[k] = step_for(&seq_walk[k], t + 1, s, q->mode, q->amt, sl);
			synth_step[k] = s;
			if (q->mute) { held_off_all(SRC_SEQ, k); continue; }
			for (int i = 0; i < SEQ_POLY; i++) {
				int n = sq[k][s][i];
				if (n >= 0) held_on(SRC_SEQ, k, scale_note(n + q->transpose), sq_len[k][s][i] < sl ? sq_len[k][s][i] : sl);
			}
		}
	}
	gate_done = 0;
	int click = sp.metronome && (t % 4) == 0;
	if (drum_run) {
		if (drum_fresh) { drum_fresh = 0; drum_next = step_for(&drum_walk, t, (int) (t % (uint32_t) dl) - 1, sp.drum_mode, sp.drum_amt, dl); }
		int s = drum_next % dl;
		drum_next = step_for(&drum_walk, t + 1, s, sp.drum_mode, sp.drum_amt, dl);
		drum_step = s;
		if (!sp.mute_d)
			for (int d = 0; d < NDRUM; d++) {
				uint8_t v = dpat[d][s];
				if (!v) continue;
				int c = v == 2 ? sp.drum_chance + (100 - sp.drum_chance) / 2 : sp.drum_chance;
				if (c >= 100 || rnd_pct() < c) drum_trigger(d, v == 2 ? 100 : 62);
			}
	}
	if (click) drum_trigger(6, (t % 16) == 0 ? 90 : 50);
}

static int32_t tick_us(uint32_t t) {
	int32_t tl = 15000000 / (sp.bpm ? sp.bpm : 110);           /* one 16th */
	int32_t sw = tl / 2 * sp.swing / 100;
	return (t & 1) ? tl - sw : tl + sw;
}

/* ---- LOOPER: a third track on the same clock. Notes are kept as played (1/32 of a step),
 * overdubbed on every pass while REC is on. ---- */
#define LQ 32                                    /* positions per 16th */
LoopEv  loop_ev[LOOP_MAX];
int     loop_n = 0, loop_bars = 2, loop_mute = 0;
volatile uint8_t loop_run = 0, loop_rec = 0;
volatile int     loop_pos = 0;
static uint8_t loop_pass = 0, rec_pass_of[4][128];
static int32_t loop_last = -1;

int seq_loop_len(void) { return loop_bars * 16 * LQ; }
static int32_t loop_pos_now(void) {
	int32_t len = tick_us(tick), L = loop_bars * 16;
	return (int32_t) ((tick % (uint32_t) L) * LQ) + phase_us / (len / LQ + 1);
}
static void loop_notes_off(void) { held_off_all(SRC_LOOP, -1); }
static void loop_fire(const LoopEv *e) {
	int note = e->note, t = e->trk;
	if (t == LT_DRUM) {                                       /* a drum hit: no note-off */
		if ((e->flags & 0x80) && !loop_mute && !sp.mute_d) drum_trigger(note % NDRUM, 100);
		return;
	}
	if (t >= NSYN) return;
	if (e->flags & 0x80) {
		if (loop_mute || ts[t].mute) held_off(SRC_LOOP, t, note);
		else held_on(SRC_LOOP, t, note, 255);
		cloud_particle(note * 21, 3, 0x6090e0);
	} else held_off(SRC_LOOP, t, note);
}
static void loop_1ms(void) {
	int32_t pos = loop_pos_now();
	loop_pos = pos;
	if (pos == loop_last) return;
	int wrapped = loop_last >= 0 && pos < loop_last;
	if (wrapped && loop_rec) loop_pass = (uint8_t) ((loop_pass + 1) & 127);
	int32_t a = loop_last;
	for (int i = 0; i < loop_n; i++) {
		const LoopEv *e = &loop_ev[i];
		if (loop_rec && (e->flags & 127) == loop_pass) continue;    /* this pass is being played live */
		int hit = a < 0 ? e->pos == pos : wrapped ? (e->pos > a || e->pos <= pos) : (e->pos > a && e->pos <= pos);
		if (hit) loop_fire(e);
	}
	loop_last = pos;
}

/* every millisecond, from the clock interrupt */
static void seq_1ms(void) {
	if (!playing) return;
	int32_t len = tick_us(tick);
	int32_t before = phase_us;
	phase_us += 1000;
	if (!gate_done && before < len * 55 / 100 && phase_us >= len * 55 / 100) { seq_gate(); gate_done = 1; }
	if (phase_us >= len) {
		phase_us -= len;
		tick++;
		play_tick(tick);
	}
	if (loop_run) loop_1ms();
}

/* ---- transport (from the screen / keys) ---- */
static void start_clock_if_needed(int was_playing) {
	if (!was_playing) { playing = 1; phase_us = 0; tick = 0; loop_last = -1; play_tick(tick); }
}
void seq_play_toggle(void) {
	uint32_t s = irq_save();
	int was = playing;
	if (seq_run) { seq_run = 0; seq_notes_off(); }
	else { seq_run = 1; seq_fresh = 1; playing = 1; start_clock_if_needed(was); }
	if (!seq_run && !drum_run && !loop_run) playing = 0;
	irq_restore(s);
}
void drum_play_toggle(void) {
	uint32_t s = irq_save();
	int was = playing;
	if (drum_run) drum_run = 0;
	else { drum_run = 1; drum_fresh = 1; playing = 1; start_clock_if_needed(was); }
	if (!seq_run && !drum_run && !loop_run) playing = 0;
	irq_restore(s);
}
void loop_play_toggle(void) {
	uint32_t s = irq_save();
	int was = playing;
	if (loop_run) { loop_run = 0; loop_rec = 0; loop_notes_off(); }
	else { loop_run = 1; loop_last = -1; playing = 1; start_clock_if_needed(was); }
	if (!seq_run && !drum_run && !loop_run) playing = 0;
	irq_restore(s);
}
void loop_rec_toggle(void) {
	uint32_t s = irq_save();
	if (loop_rec) loop_rec = 0;
	else {
		loop_pass = (uint8_t) ((loop_pass + 1) & 127);
		loop_rec = 1;
		if (!loop_run) { int was = playing; loop_run = 1; loop_last = -1; playing = 1; start_clock_if_needed(was); }
	}
	irq_restore(s);
}
void loop_clear(void) { uint32_t s = irq_save(); loop_n = 0; loop_notes_off(); irq_restore(s); }
void loop_clear_track(int lt) {
	uint32_t s = irq_save();
	int j = 0;
	for (int i = 0; i < loop_n; i++) if (loop_ev[i].trk != lt) loop_ev[j++] = loop_ev[i];
	loop_n = j;
	if (lt < NSYN) held_off_all(SRC_LOOP, lt);
	irq_restore(s);
}
int loop_count(int lt) { int n = 0; for (int i = 0; i < loop_n; i++) if (loop_ev[i].trk == lt && (loop_ev[i].flags & 0x80)) n++; return n; }
int loop_track(int tr) { return tr == TR_DRUM ? LT_DRUM : TR_SYN(tr); }
/* take away the last pass recorded; returns 0 if there was nothing */
int loop_undo(void) {
	uint32_t s = irq_save();
	int top = -1;
	for (int i = 0; i < loop_n; i++) if ((loop_ev[i].flags & 127) > top) top = loop_ev[i].flags & 127;
	int j = 0;
	if (top >= 0) for (int i = 0; i < loop_n; i++) if ((loop_ev[i].flags & 127) != top) loop_ev[j++] = loop_ev[i];
	if (top >= 0) loop_n = j;
	loop_notes_off();
	irq_restore(s);
	return top >= 0;
}
static void loop_record(int lt, int on, int note) {
	if (loop_n >= LOOP_MAX || note < 0 || note > 127) return;
	if (on) rec_pass_of[lt][note] = loop_pass;
	LoopEv *e = &loop_ev[loop_n++];
	e->pos = (uint16_t) loop_pos_now();
	e->note = (uint8_t) note;
	e->trk = (uint8_t) lt; e->pad = 0;
	e->flags = (uint8_t) ((on ? 0x80 : 0) | (on ? loop_pass : rec_pass_of[lt][note]));
}
void seq_stop_all(void) {
	uint32_t s = irq_save();
	seq_run = drum_run = 0; loop_run = loop_rec = 0; playing = 0; seq_notes_off(); loop_notes_off();
	irq_restore(s);
}
void seq_panic(void) { uint32_t s = irq_save(); seq_notes_off(); loop_notes_off(); irq_restore(s); }
/* TRACKS screen: SEQ + DRUM together. Anything playing: stop all. */
void seq_play_all_toggle(void) {
	uint32_t s = irq_save();
	if (playing) { seq_run = drum_run = 0; loop_run = loop_rec = 0; playing = 0; seq_notes_off(); loop_notes_off(); }
	else { seq_run = drum_run = 1; seq_fresh = drum_fresh = 1; if (loop_n) { loop_run = 1; loop_last = -1; } start_clock_if_needed(0); }
	irq_restore(s);
}

/* ---- DRUM RANDOM (the Studio's weights: kick on the beat, hats busy ...) ---- */
static uint8_t rv_r[NDRUM][SEQ_STEPS], rv_a[NDRUM][SEQ_STEPS];
static const uint8_t dweight_base[NDRUM] = { 30, 20, 10, 50, 10, 10, 15, 8 };
static int dweight(int d, int i) {                       /* x100 */
	switch (d) {
	case 0: return i % 4 == 0 ? 90 : 12;
	case 1: return i % 8 == 4 ? 85 : 8;
	case 2: return i % 8 == 4 ? 60 : 12;
	case 3: return i % 2 == 0 ? 90 : 40;
	case 4: return i % 4 == 2 ? 55 : 8;
	default: return dweight_base[d];
	}
}
void drum_random_new(void) { for (int d = 0; d < NDRUM; d++) for (int i = 0; i < SEQ_STEPS; i++) { rv_r[d][i] = (uint8_t) rnd32(); rv_a[d][i] = (uint8_t) rnd32(); } }
void drum_random_apply(void) {
	uint32_t s = irq_save();
	for (int d = 0; d < NDRUM; d++) for (int i = 0; i < SEQ_STEPS; i++)
		dpat[d][i] = (i < sp.drum_len && rv_r[d][i] * 100 < sp.rnd * dweight(d, i) * 255 / 100) ? (rv_a[d][i] < 64 ? 2 : 1) : 0;
	irq_restore(s);
}

/* ---- where "now" is, for live recording ---- */
static int nearest_seq_step(int t) {
	int32_t len = tick_us(tick);
	return (phase_us > len / 2 ? seq_next[t] : (synth_step[t] >= 0 ? synth_step[t] : 0)) % ts[t].len;
}
static int nearest_drum_step(void) {
	int32_t len = tick_us(tick);
	return (phase_us > len / 2 ? drum_next : (drum_step >= 0 ? drum_step : 0)) % sp.drum_len;
}

/* white key index 0..18 (or -1 for a black key), keys counted from F */
int seq_white_index(int key) {
	static const int8_t W[12] = { 0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6 };
	int w = W[key % 12];
	return w < 0 ? -1 : (key / 12) * 7 + w;
}

/* live recording state (1.2.1: per MIDI note, so any keyboard size works) */
static int8_t  rec_step[128], rec_slot[128], rec_note[128], rec_trk[128];
static int32_t rec_start[128];                           /* in 1/256 steps */
static uint8_t entry_mask = 0;
static int     entry_step = 0, entry_used = 0, entry_len_set = 1;
static uint8_t live_on[128];                             /* 0 = up, else 1 + the synth track it plays on */

static int32_t now_steps_q8(void) { int32_t len = tick_us(tick); return (int32_t) (tick * 256 + phase_us / (len / 256 + 1)); }

/* change the track the keys play. Notes still down are let go on their track; step and drum
 * recording switch off (the looper keeps recording: that is how takes are layered). */
void seq_set_track(int tr) {
	if (tr < 0 || tr >= NTRACK) return;
	for (int n = 0; n < 128; n++) if (live_on[n]) { synth_note_t(live_on[n] - 1, 0, n, 0); live_on[n] = 0; }
	rec_on = drec_on = 0;
	cur_track = tr;
	if (tr != TR_DRUM) synth_trk = TR_SYN(tr);
}

/* a played note (no SHIFT). tr = the track it plays (the selected one, or by MIDI channel),
 * note = the MIDI note as played (its real pitch), key = note - KEY 1 (for drums and step keys). */
void seq_note(int tr, int note, int key, int on, int vel) {
	if (note < 0 || note > 127) return;
	if (tr == TR_DRUM) {                                       /* DRUM track: the keys are drums (or steps) */
		if (!on) return;
		if (drum_keys_steps && tr == cur_track) {               /* STEPS page: key n = step n of the chosen drum */
			if (key >= 0 && key < sp.drum_len) {
				uint8_t *c = &dpat[drum_sel][key];
				*c = (uint8_t) ((*c + 1) % 3);
				if (*c) drum_trigger(drum_sel, *c == 2 ? 100 : 62);
				seq_cursor = key;
			}
			return;
		}
		int k = (key >= 0 && key < 32) ? key : ((key % 24) + 24) % 24;   /* outside the 32 keys: repeat */
		int w = seq_white_index(k);
		if (w < 0) return;
		int d = w % NDRUM;
		if (tr == cur_track) drum_sel = d;
		drum_trigger(d, 100);
		if (drec_on && drum_run && seq_sect == 3) { dpat[d][nearest_drum_step()] = 1; return; }   /* DRUM steps win */
		if (loop_rec && loop_run) { uint32_t s = irq_save(); loop_record(LT_DRUM, 1, d); irq_restore(s); return; }
		return;
	}
	int t = TR_SYN(tr);
	if (on) live_on[note] = (uint8_t) (t + 1);
	else {
		if (!live_on[note]) return;
		t = live_on[note] - 1;                                 /* let go on the track it started on */
		live_on[note] = 0;
	}
	synth_note_t(t, on, note, vel);
	int played = note + 12 * trk_oct[t];
	if (played < 0 || played > 127) return;
	int step_rec = seq_sect == 2 && rec_on && !loop_page && t == synth_trk;   /* 1.2.2: on STEPS, the steps win */
	if (!step_rec && loop_rec && loop_run) {                   /* the looper takes everything else played */
		uint32_t s = irq_save();
		loop_record(t, on, played);
		irq_restore(s);
		return;
	}
	if (!step_rec) return;
	int len = ts[t].len;
	uint32_t s = irq_save();
	if (seq_run) {
		int32_t now = now_steps_q8();
		if (on) {
			int st = nearest_seq_step(t);
			rec_step[note] = (int8_t) st; rec_note[note] = (int8_t) played; rec_start[note] = now; rec_trk[note] = (int8_t) t;
			rec_slot[note] = (int8_t) add_note(t, st, (int8_t) played, 1);
		} else if (rec_step[note] >= 0) {
			int st = rec_step[note], sl = rec_slot[note], rt = rec_trk[note];
			int l = (now - rec_start[note] + 128) >> 8;
			if (l < 1) l = 1;
			if (l > ts[rt].len) l = ts[rt].len;
			if (sq[rt][st][sl] == rec_note[note]) sq_len[rt][st][sl] = (uint8_t) l;
			rec_step[note] = -1;
		}
	} else {                                                   /* step entry: hold a chord, let go, the cursor moves past it */
		if (on) {
			if (!entry_held) { entry_step = seq_cursor % len; entry_mask = 0; entry_len = 1; }
			entry_mask |= (uint8_t) (1u << add_note(t, entry_step, (int8_t) played, (uint8_t) entry_len));
			entry_len_set = entry_len;
			entry_held++; entry_used = 1;
		} else if (entry_held && --entry_held == 0 && entry_used) {
			seq_cursor = (entry_step + entry_len) % len; entry_used = 0; entry_len = 1;
		}
	}
	irq_restore(s);
}

/* the pad stretched the chord being entered */
void seq_entry_len(int l) {
	if (!entry_held) return;
	if (l < 1) l = 1;
	if (l > SEQ_STEPS) l = SEQ_STEPS;
	entry_len = entry_len_set = l;
	for (int i = 0; i < SEQ_POLY; i++) if (entry_mask & (1u << i)) sq_len[synth_trk][entry_step][i] = (uint8_t) l;
}

void seq_clear_step(int st) { uint32_t s = irq_save(); for (int i = 0; i < SEQ_POLY; i++) { sq[synth_trk][st][i] = -1; sq_len[synth_trk][st][i] = 1; } irq_restore(s); }
int  seq_count(void) { int n = 0; for (int s = 0; s < SEQ_STEPS; s++) for (int i = 0; i < SEQ_POLY; i++) if (sq[synth_trk][s][i] >= 0) n++; return n; }

void seq_init(void) {
	memset(sq, -1, sizeof sq); memset(sq_len, 1, sizeof sq_len); drum_clear();
	memset(rec_step, -1, sizeof rec_step);
	for (int k = 0; k < NHELD; k++) held[k].trk = -1;
	drum_random_new();
	seq_hook_1ms = seq_1ms;
}
