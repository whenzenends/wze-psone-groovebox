/* WZE Groovebox 1.0 screens (see screens.h). The WZE-50 Studio's sections on the TV:
 *   header: SECTION > PAGE ...... info · page marks under the rule
 *   picture · bottom strip of 4 value cells (the selected one outlined)
 * Pad (port 2):
 *   HOME        D-pad picks a section, X opens it.
 *   everywhere  LEFT/RIGHT pick a value, UP/DOWN change it, L1/R1 page, TRIANGLE = HOME
 *               SELECT = play / pause (the DRUM track in DRUM, the SEQ track elsewhere)
 *               START = SHIFT: + LEFT/RIGHT volume, + X all notes off, + SELECT stop both,
 *               hold START alone = the key map
 *   SOUNDS      X plays a test note
 *   FX          X burst of grains, SQUARE freeze, CIRCLE dice
 *   SEQ / DRUM  X record on/off, SQUARE the step under the cursor (SEQ: clear it, DRUM: off/hit/accent),
 *               CIRCLE tap = new random drums (DRUM), CIRCLE hold = clear the track
 * Keyboard: plain keys play; SHIFT + key = the Studio's shortcuts; hold SHIFT alone = the key map. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <psxpad.h>

#include "ui/screens.h"
#include "gfx/gfx.h"
#include "data/shapes.h"
#include "snd/synth.h"
#include "snd/spu.h"
#include "snd/drums.h"
#include "seq/seq.h"
#include "fx/cloud.h"
#include "sys/clock.h"
#include "io/midimap.h"

/* 1.2: the selected synth track's pattern and settings */
#define SQ    sq[synth_trk]
#define SQL   sq_len[synth_trk]
#define TS    ts[synth_trk]
#define SSTEP synth_step[synth_trk]
/* track colours: always the same, everywhere (1.2) */
static const uint32_t trk_col[NTRACK] = { 0xe0a040, 0x40c0c0, 0xa080f0, 0xf0e060 };

enum { S_HOME = -1, S_SND, S_FX, S_SEQ, S_DRM, S_SET, S_TRK, S_LOOP, NUM_SECT };   /* S_SEQ stays 2 (seq.c) */
static const char *const sect_names[NUM_SECT] = { "SOUNDS", "FX", "STEPS", "STEPS", "SETTINGS", "TRACKS", "LOOPER" };
static const char *const sect_short[NUM_SECT] = { "SND", "FX", "SEQ", "DRM", "SET", "TRK", "LOOP" };
/* HOME tiles (1.2): SOUNDS and STEPS open the drum pages when the DRUM track is selected */
#define NTILE 6
static const int8_t tiles[NTILE] = { S_TRK, S_SND, S_FX, S_SEQ, S_LOOP, S_SET };
static const char *const tile_desc[NTILE] = { "ALL 4 TRACKS", "TRACK SOUND", "CLOUD, REVERB", "TRACK STEPS", "TAKES, LAYERS", "VOLUME, MIDI" };

/* ---- values ---- */
enum {
	V_NONE, V_ATT, V_DEC, V_SUS, V_REL, V_SH0, V_SH1, V_SH2, V_SH3,
	V_WAVE, V_MONO, V_GLIDE, V_LEVEL, V_PRESET, V_ENG, V_OCT, V_HOLD,
	V_CMODE, V_CACT, V_CTIME, V_CSHAPE, V_CPITCH, V_CSPREAD, V_CLEVEL, V_FREEZE,
	V_RVTYPE, V_RVWET, V_RVPUSH, V_RVIN,
	V_MASTER, V_SYNTH, V_DRUMS, V_CLICK,
	V_STEP, V_TRANSP, V_SLEN, V_SMUTE, V_BPM, V_SWING, V_SMODE, V_SAMT, V_ROOT, V_SCALE, V_DRIFT, V_EVERY,
	V_DSEL, V_DSTEP, V_DVOL, V_DKEYS, V_DLEN, V_DCHANCE, V_DMODE, V_DAMT, V_DRND, V_DMUTE,
	V_KIT, V_DENG, V_DLEVEL, V_DSEND, V_DTUNE, V_DDECAY, V_DTONE, V_DOCT,
	V_LBARS, V_LMUTE, V_MCH, V_MBASE, V_MSHIFT, V_MLEARN,
	V_CHORD, V_TREV, V_TMUTE, V_TRK, V_TVOL
};
typedef struct { const char *name; uint8_t v[4]; } Page;
static const Page snd_pages[] = {
	{ "ENV",   { V_ATT, V_DEC, V_SUS, V_REL } },
	{ "TONE",  { V_SH0, V_SH1, V_SH2, V_SH3 } },
	{ "VOICE", { V_WAVE, V_MONO, V_GLIDE, V_LEVEL } },
	{ "SOUND", { V_PRESET, V_ENG, V_OCT, V_HOLD } },
	{ "TRACK", { V_CHORD, V_TREV, V_TMUTE, V_NONE } } };
static const Page trk_pages[] = { { "MIX", { V_TRK, V_TVOL, V_TMUTE, V_TREV } } };
static const Page fx_pages[] = {
	{ "CLOUD",  { V_CMODE, V_CACT, V_CTIME, V_CSHAPE } },
	{ "GRAINS", { V_CPITCH, V_CSPREAD, V_CLEVEL, V_FREEZE } },
	{ "SPACE",  { V_RVTYPE, V_RVWET, V_RVPUSH, V_RVIN } } };
static const Page seq_pages[] = {
	{ "STEPS", { V_STEP, V_TRANSP, V_SLEN, V_SMUTE } },
	{ "PLAY",  { V_BPM, V_SWING, V_SMODE, V_SAMT } },
	{ "SCALE", { V_ROOT, V_SCALE, V_DRIFT, V_EVERY } } };
static const Page loop_pages[] = { { "TAKES", { V_TRK, V_LBARS, V_BPM, V_LMUTE } } };
static const Page drm_pages[] = {
	{ "STEPS", { V_NONE, V_NONE, V_NONE, V_NONE } },            /* its own controls: see pad_drum_grid */
	{ "PLAY",  { V_BPM, V_SWING, V_DLEN, V_DCHANCE } },
	{ "MODE",  { V_DMODE, V_DAMT, V_DRND, V_DMUTE } },
	{ "KIT",   { V_KIT, V_DENG, V_DLEVEL, V_DSEND } },
	{ "TYPE",  { V_DTUNE, V_DDECAY, V_DTONE, V_DVOL } } };
static const Page set_pages[] = {
	{ "VOLUME", { V_MASTER, V_SYNTH, V_DRUMS, V_CLICK } },
	{ "MIDI",   { V_MCH, V_MBASE, V_MSHIFT, V_MLEARN } },
	{ "SYSTEM", { V_HOLD, V_OCT, V_NONE, V_NONE } } };
static const Page *const sect_pages[NUM_SECT] = { snd_pages, fx_pages, seq_pages, drm_pages, set_pages, trk_pages, loop_pages };
static const int sect_npages[NUM_SECT] = { 5, 3, 3, 5, 3, 1, 1 };
enum { PG_SND_ENV, PG_SND_TONE, PG_SND_VOICE, PG_SND_SOUND, PG_SND_TRACK };
enum { PG_SEQ_STEPS, PG_SEQ_PLAY, PG_SEQ_SCALE };
enum { PG_SET_VOLUME, PG_SET_MIDI, PG_SET_SYSTEM };
enum { PG_DRM_STEPS, PG_DRM_PLAY, PG_DRM_MODE, PG_DRM_KIT, PG_DRM_TYPE };

static int sect = S_HOME, home_sel = 0;
static int page_of[NUM_SECT], val_of[NUM_SECT];

static int rv_type = 5, rv_wet = 40, rv_push = 0, rv_in = 60;
static int master = 90;

static char toast[32];
static uint32_t toast_until;
static int pad_shift, key_shift;
static uint32_t pad_shift_ms, key_shift_ms;
static int shift_used;
static uint32_t frame;
static uint32_t drum_edit_ms;

static const uint32_t face_col[4] = { COL_TRI, COL_CIR, COL_CRS, COL_SQR };

static void say(const char *s) { strncpy(toast, s, sizeof toast - 1); toast[sizeof toast - 1] = 0; toast_until = sys_ms + 1200; }
void screens_say(const char *s) { say(s); }
static int clampi(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

static void apply_fx(void) {
	spu_reverb_levels(rv_wet, rv_in);
	spu_reverb_push(rv_push, cloud_freeze);
}

static void say(const char *s);
static void rec_press(void);
static void set_sect(int s) {
	/* 1.2: the screens follow the track: SOUNDS / STEPS of the DRUM track are the drum pages */
	if (cur_track == TR_DRUM && s == S_SND) { s = S_DRM; page_of[S_DRM] = PG_DRM_KIT; }
	else if (cur_track == TR_DRUM && s == S_SEQ) { s = S_DRM; if (page_of[S_DRM] >= PG_DRM_KIT) page_of[S_DRM] = PG_DRM_STEPS; }
	else if (cur_track != TR_DRUM && s == S_DRM) s = page_of[S_DRM] >= PG_DRM_KIT ? S_SND : S_SEQ;
	sect = s;
	seq_sect = s;
}

/* L2 / R2, SHIFT + turn: the next / previous track; the open section follows it */
static void track_step(int d) {
	seq_set_track((cur_track + d + NTRACK) % NTRACK);
	if (sect >= 0) set_sect(sect);
	say(track_names[cur_track]);
}

void screens_init(void) {
	spu_reverb_preset(rv_type);
	apply_fx();
	spu_master(master);
}

uint32_t screens_drum_edit_ms(void) { return drum_edit_ms; }

static const char *val_label(int id) {
	switch (id) {
	case V_ATT: return "ATTACK"; case V_DEC: return "DECAY"; case V_SUS: return "SUSTAIN"; case V_REL: return "RELEASE";
	case V_SH0: case V_SH1: case V_SH2: case V_SH3: return shape_names[synth_patch.eng][id - V_SH0];
	case V_WAVE: return "WAVE"; case V_MONO: return "MONO"; case V_GLIDE: return "GLIDE"; case V_LEVEL: return "LEVEL";
	case V_PRESET: return "PRESET"; case V_ENG: return "ENGINE"; case V_OCT: return "OCTAVE"; case V_HOLD: return "HOLD";
	case V_CMODE: return "MODE"; case V_CACT: return "ACTIVITY"; case V_CTIME: return "TIME"; case V_CSHAPE: return "SHAPE";
	case V_CPITCH: return "PITCH"; case V_CSPREAD: return "SPREAD"; case V_CLEVEL: return "GRAINS"; case V_FREEZE: return "FREEZE";
	case V_RVTYPE: return "SPACE"; case V_RVWET: return "WET"; case V_RVPUSH: return "PUSH"; case V_RVIN: return "INPUT";
	case V_MASTER: return "MASTER"; case V_SYNTH: return "SYNTH"; case V_DRUMS: return "DRUMS"; case V_CLICK: return "CLICK";
	case V_STEP: return "STEP"; case V_TRANSP: return "TRANSP"; case V_SLEN: case V_DLEN: return "LENGTH";
	case V_SMUTE: case V_DMUTE: return "MUTE"; case V_BPM: return "BPM"; case V_SWING: return "SWING";
	case V_SMODE: case V_DMODE: return "MODE";
	case V_SAMT: return seq_mode_amt[TS.mode]; case V_DAMT: return seq_mode_amt[sp.drum_mode];
	case V_ROOT: return "ROOT"; case V_SCALE: return "SCALE"; case V_DRIFT: return "DRIFT"; case V_EVERY: return "EVERY";
	case V_DSEL: return "DRUM"; case V_DSTEP: return "STEP"; case V_DVOL: return "VOLUME"; case V_DKEYS: return "KEYS";
	case V_DCHANCE: return "CHANCE"; case V_DRND: return "RANDOM";
	case V_KIT: return "KIT"; case V_DENG: return "ENGINE"; case V_DLEVEL: return "LEVEL"; case V_DSEND: return "REVERB";
	case V_DTUNE: return "TUNE"; case V_DDECAY: return "DECAY"; case V_DTONE: return "TONE"; case V_DOCT: return "OCTAVE";
	case V_LBARS: return "BARS"; case V_LMUTE: return "MUTE";
	case V_MCH: return "CHANNEL"; case V_MBASE: return "KEY 1"; case V_MSHIFT: return "SHIFT"; case V_MLEARN: return "LEARN";
	case V_CHORD: return "CHORD"; case V_TREV: return "REVERB"; case V_TMUTE: return "MUTE";
	case V_TRK: return "TRACK"; case V_TVOL: return "VOLUME";
	}
	return "";
}

static int val_ok(int id) {
	if (id >= V_SH0 && id <= V_SH3) return shape_ok[synth_patch.eng][id - V_SH0];
	if (id == V_CHORD) return synth_trk == TB_CHORD;
	return id != V_NONE;
}

static int val_get(int id) {
	Patch *p = &synth_patch;
	int d = drum_sel;
	switch (id) {
	case V_ATT: return p->att; case V_DEC: return p->dec; case V_SUS: return p->sus; case V_REL: return p->rel;
	case V_SH0: case V_SH1: case V_SH2: case V_SH3: return p->sh[id - V_SH0];
	case V_WAVE: return p->var; case V_MONO: return p->mono; case V_GLIDE: return p->glide; case V_LEVEL: return p->lvl;
	case V_PRESET: return synth_preset_idx; case V_ENG: return p->eng; case V_OCT: return synth_octave; case V_HOLD: return synth_hold;
	case V_CMODE: return cloud.mode; case V_CACT: return cloud.act; case V_CTIME: return cloud.time; case V_CSHAPE: return cloud.shape;
	case V_CPITCH: return cloud.pitch; case V_CSPREAD: return cloud.spread; case V_CLEVEL: return cloud.level; case V_FREEZE: return cloud_freeze;
	case V_RVTYPE: return rv_type; case V_RVWET: return rv_wet; case V_RVPUSH: return rv_push; case V_RVIN: return rv_in;
	case V_MASTER: return master; case V_SYNTH: return synth_level; case V_DRUMS: case V_DLEVEL: return drum.level; case V_CLICK: return sp.metronome;
	case V_STEP: return seq_cursor + 1; case V_TRANSP: return TS.transpose; case V_SLEN: return TS.len; case V_SMUTE: return TS.mute;
	case V_BPM: return sp.bpm; case V_SWING: return sp.swing; case V_SMODE: return TS.mode; case V_SAMT: return TS.amt;
	case V_ROOT: return sp.root; case V_SCALE: return sp.scale; case V_DRIFT: return sp.drift; case V_EVERY: return sp.every;
	case V_DVOL: return drum.lvl[d];
	case V_DLEN: return sp.drum_len; case V_DCHANCE: return sp.drum_chance; case V_DMODE: return sp.drum_mode; case V_DAMT: return sp.drum_amt;
	case V_DRND: return sp.rnd; case V_DMUTE: return sp.mute_d;
	case V_KIT: return drum.kit; case V_DENG: return drum.engine; case V_DSEND: return drum.send;
	case V_DTUNE: return drum.tune[d]; case V_DDECAY: return drum.decay[d]; case V_DTONE: return drum.tone[d]; case V_DOCT: return drum.oct[d];
	case V_LBARS: return loop_bars; case V_LMUTE: return loop_mute;
	case V_MCH: return midimap.ch; case V_MBASE: return midimap.base; case V_MLEARN: return midimap_learn;
	case V_CHORD: return trk_chord[synth_trk];
	case V_TREV:  return cur_track == TR_DRUM ? drum.send : trk_rev[synth_trk];
	case V_TMUTE: return cur_track == TR_DRUM ? sp.mute_d : TS.mute;
	case V_TRK:   return cur_track;
	case V_TVOL:  return cur_track == TR_DRUM ? drum.level : synth_patch.lvl;
	}
	return 0;
}

static void val_fmt(int id, char *s) {
	int x = val_get(id);
	if (!val_ok(id)) { strcpy(s, "n/a"); return; }
	switch (id) {
	case V_WAVE:   strcpy(s, var_names[synth_patch.eng][x]); break;
	case V_ENG:    strcpy(s, eng_names[x]); break;
	case V_CHORD:  strcpy(s, chord_names[x]); break;
	case V_TRK:    strcpy(s, track_names[x]); break;
	case V_MONO: case V_HOLD: case V_FREEZE: case V_CLICK: case V_SMUTE: case V_DMUTE: case V_DSEND: case V_TREV: case V_TMUTE:
	               strcpy(s, x ? "ON" : "OFF"); break;
	case V_DKEYS:  strcpy(s, x ? "STEPS" : "DRUMS"); break;
	case V_OCT: case V_TRANSP: case V_DOCT: if (x) sprintf(s, "%+d", x); else strcpy(s, "0"); break;
	case V_PRESET: if (x < 0) strcpy(s, "USER"); else strcpy(s, synth_presets[x].name); break;
	case V_CMODE:  strcpy(s, cloud_mode_names[x]); break;
	case V_CPITCH: sprintf(s, "%d OCT", x); break;
	case V_RVTYPE: strcpy(s, spu_reverb_name(x)); break;
	case V_SMODE: case V_DMODE: strcpy(s, seq_mode_names[x]); break;
	case V_ROOT:   strcpy(s, root_names[x]); break;
	case V_SCALE:  strcpy(s, scale_names[x]); break;
	case V_DRIFT:  strcpy(s, drift_names[x]); break;
	case V_EVERY:  strcpy(s, every_names[x]); break;
	case V_DSEL:   strcpy(s, drum_short[x]); break;
	case V_KIT:    strcpy(s, drum_kits[x].name); break;
	case V_DENG:   strcpy(s, x ? "CHIP" : "ANALOG"); break;
	case V_LMUTE:  strcpy(s, x ? "ON" : "OFF"); break;
	case V_MCH:    if (x == MIDI_CH_TRACKS) strcpy(s, "1-4 TRKS"); else if (x) sprintf(s, "%d", x); else strcpy(s, "ANY"); break;
	case V_MBASE:  sprintf(s, "%s%d", root_names[x % 12], x / 12 - 1); break;
	case V_MSHIFT: midimap_name_shift(s); break;
	case V_MLEARN: strcpy(s, x == 1 ? "KEY 1?" : x == 2 ? "SHIFT?" : "PRESS X"); break;
	default:       sprintf(s, "%d", x); break;
	}
}

static void drum_edit(int d) { drums_changed(d); drum_edit_ms = sys_ms; }

static void val_change(int id, int d) {
	Patch *p = &synth_patch;
	int s1 = d > 0 ? 1 : -1, ds = drum_sel;
	if (!val_ok(id)) return;
	switch (id) {
	case V_ATT: p->att = (uint8_t) clampi(p->att + d, 0, 100); break;
	case V_DEC: p->dec = (uint8_t) clampi(p->dec + d, 0, 100); break;
	case V_SUS: p->sus = (uint8_t) clampi(p->sus + d, 0, 100); break;
	case V_REL: p->rel = (uint8_t) clampi(p->rel + d, 0, 100); break;
	case V_SH0: case V_SH1: case V_SH2: case V_SH3: p->sh[id - V_SH0] = (uint8_t) clampi(p->sh[id - V_SH0] + d, 0, 100); break;
	case V_WAVE:  p->var = (uint8_t) clampi(p->var + s1, 0, eng_nvar[p->eng] - 1); break;
	case V_MONO:  p->mono = d > 0; synth_all_off(); break;
	case V_GLIDE: p->glide = (uint8_t) clampi(p->glide + d, 0, 100); break;
	case V_LEVEL: p->lvl = (uint8_t) clampi(p->lvl + d, 0, 100); break;
	case V_ENG:   p->eng = (uint8_t) clampi(p->eng + s1, 0, NUM_ENG - 1); if (p->var >= eng_nvar[p->eng]) p->var = 0; break;
	case V_PRESET: { int i = clampi(synth_preset_idx + s1, 0, NUM_PRESETS - 1); synth_load_preset(i); say(synth_presets[i].name); return; }
	case V_OCT:   synth_all_off(); synth_octave = (int8_t) clampi(synth_octave + s1, -2, 2); return;
	case V_HOLD:  synth_hold = d > 0; if (!synth_hold) synth_all_off(); return;
	case V_CMODE:  cloud.mode = clampi(cloud.mode + s1, 0, CM_COUNT - 1); return;
	case V_CACT:   cloud.act = clampi(cloud.act + d, 0, 100); return;
	case V_CTIME:  cloud.time = clampi(cloud.time + d, 0, 100); return;
	case V_CSHAPE: cloud.shape = clampi(cloud.shape + d, 0, 100); return;
	case V_CPITCH: cloud.pitch = clampi(cloud.pitch + s1, 0, 3); return;
	case V_CSPREAD: cloud.spread = clampi(cloud.spread + d, 0, 100); return;
	case V_CLEVEL: cloud.level = clampi(cloud.level + d, 0, 100); return;
	case V_FREEZE: cloud_freeze = d > 0; apply_fx(); return;
	case V_RVTYPE: rv_type = clampi(rv_type + s1, 0, spu_reverb_count() - 1); spu_reverb_preset(rv_type); apply_fx(); return;
	case V_RVWET:  rv_wet = clampi(rv_wet + d, 0, 100); apply_fx(); return;
	case V_RVPUSH: rv_push = clampi(rv_push + d, 0, 100); apply_fx(); return;
	case V_RVIN:   rv_in = clampi(rv_in + d, 0, 100); apply_fx(); return;
	case V_MASTER: master = clampi(master + d, 0, 100); spu_master(master); return;
	case V_SYNTH:  synth_level = (uint8_t) clampi(synth_level + d, 0, 100); return;
	case V_DRUMS: case V_DLEVEL: drum.level = (uint8_t) clampi(drum.level + d, 0, 100); return;
	case V_CLICK:  sp.metronome = d > 0; return;
	case V_STEP:   seq_cursor = (seq_cursor + s1 + TS.len) % TS.len; return;
	case V_TRANSP: TS.transpose = clampi(TS.transpose + s1, -12, 12); return;
	case V_SLEN:   TS.len = clampi(TS.len + s1, 1, SEQ_STEPS); if (seq_cursor >= TS.len) seq_cursor = 0; return;
	case V_SMUTE:  TS.mute = d > 0; return;
	case V_BPM:    sp.bpm = clampi(sp.bpm + s1 * (d > 1 || d < -1 ? 4 : 1), 50, 220); return;
	case V_SWING:  sp.swing = clampi(sp.swing + d, 0, 70); return;
	case V_SMODE:  TS.mode = clampi(TS.mode + s1, 0, SM_COUNT - 1); return;
	case V_SAMT:   TS.amt = clampi(TS.amt + d, 0, 100); return;
	case V_ROOT:   sp.root = (sp.root + s1 + 12) % 12; return;
	case V_SCALE:  sp.scale = clampi(sp.scale + s1, 0, NSCALE - 1); return;
	case V_DRIFT:  sp.drift = clampi(sp.drift + s1, 0, DR_COUNT - 1); return;
	case V_EVERY:  sp.every = clampi(sp.every + s1, 0, 3); return;
	case V_DSEL:   drum_sel = (drum_sel + s1 + NDRUM) % NDRUM; return;
	case V_DSTEP:  seq_cursor = (seq_cursor % sp.drum_len + s1 + sp.drum_len) % sp.drum_len; return;
	case V_DVOL:   drum.lvl[ds] = (uint8_t) clampi(drum.lvl[ds] + d, 0, 100); return;
	case V_DLEN:   sp.drum_len = clampi(sp.drum_len + s1, 1, SEQ_STEPS); return;
	case V_DCHANCE: sp.drum_chance = clampi(sp.drum_chance + d, 0, 100); return;
	case V_DMODE:  sp.drum_mode = clampi(sp.drum_mode + s1, 0, SM_COUNT - 1); return;
	case V_DAMT:   sp.drum_amt = clampi(sp.drum_amt + d, 0, 100); return;
	case V_DRND:   sp.rnd = clampi(sp.rnd + d, 0, 100); drum_random_apply(); return;
	case V_DMUTE:  sp.mute_d = d > 0; return;
	case V_KIT:    drums_load_kit(clampi(drum.kit + s1, 0, DRUM_NKITS - 1)); drum_edit_ms = sys_ms; say(drum_kits[drum.kit].name); return;
	case V_DENG:   drum.engine = d > 0; drum_edit(-1); return;
	case V_DSEND:  drum.send = d > 0; return;
	case V_DTUNE:  drum.tune[ds] = (uint8_t) clampi(drum.tune[ds] + d, 0, 100); drum_edit(ds); return;
	case V_DDECAY: drum.decay[ds] = (uint8_t) clampi(drum.decay[ds] + d, 0, 100); drum_edit(ds); return;
	case V_DTONE:  drum.tone[ds] = (uint8_t) clampi(drum.tone[ds] + d, 0, 100); drum_edit(ds); return;
	case V_DOCT:   drum.oct[ds] = (int8_t) clampi(drum.oct[ds] + s1, -1, 1); drum_edit(ds); return;
	case V_LBARS:  { static const int b[4] = { 1, 2, 4, 8 }; int i = 0; while (i < 3 && b[i] != loop_bars) i++;
	               loop_bars = b[clampi(i + s1, 0, 3)]; return; }
	case V_LMUTE:  loop_mute = d > 0; return;
	case V_MCH:    midimap.ch = clampi(midimap.ch + s1, 0, MIDI_CH_TRACKS); return;
	case V_MBASE:  midimap.base = clampi(midimap.base + s1, 0, 96); return;
	case V_MSHIFT: midimap.shift_type = SHIFT_WZE; return;
	case V_MLEARN: return;
	case V_CHORD:  trk_chord[synth_trk] = (uint8_t) clampi(trk_chord[synth_trk] + s1, 0, NCHORD - 1); return;
	case V_TREV:   if (cur_track == TR_DRUM) drum.send = d > 0; else trk_rev[synth_trk] = d > 0; return;
	case V_TMUTE:  if (cur_track == TR_DRUM) sp.mute_d = d > 0; else TS.mute = d > 0; return;
	case V_TRK:    track_step(s1); return;
	case V_TVOL:   if (cur_track == TR_DRUM) drum.level = (uint8_t) clampi(drum.level + d, 0, 100);
	               else synth_patch.lvl = (uint8_t) clampi(synth_patch.lvl + d, 0, 100);
	               return;
	}
	synth_changed = 1;
	synth_settings_changed();
}

static void go(int s, int page, int cell) { set_sect(s); page_of[s] = page; val_of[s] = cell; }

/* ---- keyboard shortcuts (SHIFT + key) ---- */
static const uint8_t white_keys[19] = { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24, 26, 28, 29, 31 };
static uint32_t key_down_ms[32];
static int8_t held_user = -1;
static int8_t held_clear = -1;

static void play_toggle(int drums) {
	if (drums) { drum_play_toggle(); say(drum_run ? "DRUM PLAY" : "DRUM PAUSE"); }
	else { seq_play_toggle(); say(seq_run ? "SEQ PLAY" : "SEQ PAUSE"); }
}

void screens_shortcut(int key, int down) {
	if (key < 0 || key > 31) return;
	shift_used = 1;
	if (!down) {
		if (held_user >= 0 && user_keys[held_user] == key) {
			char s[24];
			if (synth_user_load(held_user)) sprintf(s, "U%d LOADED", held_user + 1); else sprintf(s, "U%d IS EMPTY", held_user + 1);
			say(s); held_user = -1;
		}
		if (held_clear >= 0 && key == 1) { say("HOLD SHIFT+2 TO CLEAR"); held_clear = -1; }
		return;
	}
	key_down_ms[key] = sys_ms;
	if (key == 28) { play_toggle(0); return; }
	if (key == 30) { play_toggle(1); return; }
	if (sect == S_HOME || sect == S_SND) {
		if (key == 0 || key == 31) {
			synth_all_off();
			synth_octave = (int8_t) clampi(synth_octave + (key ? 1 : -1), -2, 2);
			char s[16]; if (synth_octave) sprintf(s, "OCTAVE %+d", synth_octave); else strcpy(s, "OCTAVE 0");
			say(s); return;
		}
	}
	switch (sect) {
	case S_SND:
		for (int i = 0; i < NUM_PRESETS; i++) if (synth_presets[i].key == key) { synth_load_preset(i); say(synth_presets[i].name); return; }
		for (int i = 0; i < NUM_USER; i++) if (user_keys[i] == key) { held_user = (int8_t) i; return; }
		break;
	case S_FX:
		if (key == 31) { cloud_freeze ^= 1; apply_fx(); say(cloud_freeze ? "FREEZE" : "FREEZE OFF"); return; }
		for (int i = 0; i < spu_reverb_count() && i < 17; i++)
			if (white_keys[i] == key) { rv_type = i; spu_reverb_preset(rv_type); apply_fx(); go(S_FX, 2, 0); say(spu_reverb_name(i)); return; }
		for (int i = 0; i < CM_COUNT; i++)
			if (user_keys[i] == key) { cloud.mode = i; go(S_FX, 0, 0); say(cloud_mode_names[i]); return; }
		if (key == user_keys[CM_COUNT]) { cloud_burst(); return; }
		break;
	case S_SEQ:
		if (key == 0) play_toggle(0);
		else if (key == 1) held_clear = 1;
		else if (key == 2) rec_press();
		else if (key == 4) go(S_SEQ, PG_SEQ_PLAY, 0);
		else if (key == 6) go(S_SEQ, PG_SEQ_PLAY, 2);
		else if (key == 7) go(S_SEQ, PG_SEQ_STEPS, 1);
		else if (key == 9) go(S_SEQ, PG_SEQ_SCALE, 0);
		break;
	case S_LOOP:
		if (key == 0) { loop_play_toggle(); say(loop_run ? "LOOP PLAY" : "LOOP STOP"); }
		else if (key == 2) rec_press();
		else if (key == 1) { if (loop_undo()) say("UNDO LAST PASS"); }
		break;
	case S_DRM:
		if (key == 0) play_toggle(1);
		else if (key == 1) held_clear = 1;
		else if (key == 2) rec_press();
		else if (key == 4) go(S_DRM, PG_DRM_PLAY, 0);
		else if (key == 6) go(S_DRM, PG_DRM_MODE, 0);
		else if (key == 7) go(S_DRM, PG_DRM_TYPE, 0);
		else if (key == 9) { go(S_DRM, PG_DRM_STEPS, 0); say("KEYS = STEPS"); }
		else if (key == 11) { drum_random_new(); drum_random_apply(); go(S_DRM, PG_DRM_MODE, 2); say("RANDOM ROLL!"); }
		else if (key == 12) go(S_DRM, PG_DRM_KIT, 0);
		break;
	}
}

void screens_shift(int held) {
	key_shift = held;
	if (held) { key_shift_ms = sys_ms; shift_used = 0; }
}
void screens_shift_used(void) { shift_used = 1; }   /* SHIFT + encoder: no key map pop-up */

int screens_drum_view(void) { return cur_track == TR_DRUM; }

/* ---- pad ---- */
static int rep_t;
static int repeat_ud(const Input *in) {
	if (in->pressed & (PAD_UP | PAD_DOWN)) { rep_t = 14; return 1; }
	if (in->down & (PAD_UP | PAD_DOWN)) { if (--rep_t <= 0) { rep_t = 3; return 1; } }
	return 0;
}
static int rep_lr;
static int repeat_lr(const Input *in) {
	if (in->pressed & (PAD_LEFT | PAD_RIGHT)) { rep_lr = 14; return 1; }
	if (in->down & (PAD_LEFT | PAD_RIGHT)) { if (--rep_lr <= 0) { rep_lr = 3; return 1; } }
	return 0;
}
static uint32_t circle_ms;
static int listen_id[SEQ_POLY] = { -1, -1, -1 };

/* 1.2.2: record follows the screen. STEPS records into the steps, DRUM steps into the drums,
 * LOOPER into the looper; only one is armed at a time. Other screens don't record. */
static void rec_press(void) {
	if (sect == S_SEQ || sect == S_DRM) {
		uint8_t *r = sect == S_SEQ ? (uint8_t *) &rec_on : (uint8_t *) &drec_on;
		*r ^= 1;
		if (*r && loop_rec) loop_rec_toggle();                   /* the looper stops recording */
		say(*r ? (sect == S_SEQ ? "STEP REC ON" : "DRUM REC ON") : "REC OFF");
	} else if (sect == S_LOOP) {
		loop_rec_toggle();
		if (loop_rec) rec_on = drec_on = 0;
		say(loop_rec ? "LOOP REC" : "LOOP REC OFF");
	} else say("REC: OPEN STEPS OR LOOPER");
}

static int circle_fired, cross_note, cross_fired, cross_sect, circle_sect;
static uint32_t cross_ms;

/* the drum steps page: LEFT/RIGHT step, UP/DOWN drum (a grid editor; everything else as everywhere) */
static void pad_drum_grid(const Input *in) {
	int L = sp.drum_len;
	if (repeat_lr(in)) seq_cursor = (seq_cursor % L + ((in->down & PAD_RIGHT) ? 1 : -1) + L) % L;
	if (in->pressed & (PAD_UP | PAD_DOWN)) {
		drum_sel = (drum_sel + ((in->pressed & PAD_DOWN) ? 1 : -1) + NDRUM) % NDRUM;
		drum_trigger(drum_sel, 80);
	}
}

/* 1.2.1: one meaning per button, everywhere:
 *   SELECT play / stop all · SQUARE record · CIRCLE tap undo / hold clear · X do (tap) / more (hold)
 *   TRIANGLE HOME · L1 R1 page · L2 R2 track · D-pad: LEFT/RIGHT pick a value (past the end = next
 *   page), UP/DOWN change it. On the STEPS screens SQUARE / CIRCLE work on the steps, everywhere
 *   else on the looper (the selected track's take). START = pad SHIFT. */
void screens_pad(const Input *in) {
	frame++;
	if (in->pressed & PAD_START) { pad_shift = 1; pad_shift_ms = sys_ms; shift_used = 0; }
	if (!(in->down & PAD_START)) pad_shift = 0;
	if (pad_shift) {
		if (in->pressed & ~PAD_START) shift_used = 1;
		if (repeat_lr(in)) { master = clampi(master + ((in->down & PAD_RIGHT) ? 5 : -5), 0, 100); spu_master(master);
			char s[16]; sprintf(s, "VOLUME %d", master); say(s); }
		if (in->pressed & PAD_CROSS) { seq_panic(); synth_all_off(); drums_all_off(); spu_panic(); say("ALL NOTES OFF"); }
		if (in->pressed & PAD_SELECT) { seq_stop_all(); say("STOP"); }
		if (in->pressed & PAD_CIRCLE) { loop_clear(); say("WHOLE LOOP CLEARED"); }
		return;
	}
	if (in->pressed & PAD_R2) track_step(1);
	if (in->pressed & PAD_L2) track_step(-1);
	if (in->pressed & PAD_SELECT) { seq_play_all_toggle(); say(playing ? "PLAY" : "STOP"); }
	if (sect == S_HOME) {
		if (in->pressed & (PAD_RIGHT | PAD_DOWN)) home_sel = (home_sel + 1) % NTILE;
		if (in->pressed & (PAD_LEFT | PAD_UP))    home_sel = (home_sel + NTILE - 1) % NTILE;
		if (in->pressed & PAD_CROSS) { set_sect(tiles[home_sel]); return; }
	}
	if (in->pressed & PAD_TRIANGLE) {
		for (int i = 0; i < NTILE; i++) if (tiles[i] == sect || (sect == S_DRM && tiles[i] == (page_of[S_DRM] >= PG_DRM_KIT ? S_SND : S_SEQ))) home_sel = i;
		set_sect(S_HOME); return;
	}
	int steps = sect == S_SEQ || sect == S_DRM;
	int drm = sect == S_DRM;

	/* SQUARE = record */
	if (in->pressed & PAD_SQUARE) {
		rec_press();
	}
	/* CIRCLE: tap = undo / clear the step, hold = clear (the track's steps, or its take) */
	if (in->pressed & PAD_CIRCLE) { circle_ms = sys_ms; circle_fired = 0; circle_sect = sect; }
	if (circle_ms && circle_sect != sect) circle_ms = 0;          /* pressed on another screen: not for this one */
	if (circle_ms && (in->down & PAD_CIRCLE) && !circle_fired && sys_ms - circle_ms > 600) {
		circle_fired = 1;
		if (drm) { drum_clear(); say("DRUMS CLEARED"); }
		else if (steps) { seq_clear(); seq_cursor = 0; say("STEPS CLEARED"); }
		else { loop_clear_track(loop_track(cur_track)); say("TAKE CLEARED"); }
	}
	if (circle_ms && !(in->down & PAD_CIRCLE)) {
		if (!circle_fired) {
			if (drm) { dpat[drum_sel][seq_cursor % sp.drum_len] = 0; say("STEP CLEARED"); }
			else if (steps) { seq_clear_step(seq_cursor % TS.len); say("STEP CLEARED"); }
			else say(loop_undo() ? "UNDO LAST PASS" : "LOOP IS EMPTY");
		}
		circle_ms = 0;
	}
	/* X = do: tap here, and on some screens hold for more (FX dice, DRUM random roll) */
	if (in->pressed & PAD_CROSS) { cross_ms = sys_ms; cross_fired = 0; cross_sect = sect; }
	if (cross_ms && cross_sect != sect) cross_ms = 0;
	int x_tap = 0, x_hold = 0;
	if (cross_ms && (in->down & PAD_CROSS) && !cross_fired && sys_ms - cross_ms > 600) { cross_fired = 1; x_hold = 1; }
	if (cross_ms && !(in->down & PAD_CROSS)) { x_tap = !cross_fired; cross_ms = 0; }
	switch (sect) {
	case S_TRK:  if (in->pressed & PAD_CROSS) { set_sect(S_SND); return; } break;
	case S_SND:
		if (in->pressed & PAD_CROSS) { synth_note(1, 60, 100); cross_note = 1; }
		if (cross_note && !(in->down & PAD_CROSS)) { synth_note(0, 60, 0); cross_note = 0; }
		break;
	case S_FX:
		if (x_tap) cloud_burst();
		if (x_hold) { cloud_dice(); say("DICE!"); }
		break;
	case S_SET:
		if ((in->pressed & PAD_CROSS) && page_of[S_SET] == PG_SET_MIDI) {
			if (midimap_learn) midimap_learn_skip(); else midimap_learn_start();
		}
		break;
	case S_LOOP:
		if (in->pressed & PAD_CROSS) { loop_play_toggle(); say(loop_run ? "LOOP PLAY" : "LOOP STOP"); }
		break;
	case S_DRM:
		if (x_tap) {
			uint8_t *c = &dpat[drum_sel][seq_cursor % sp.drum_len];
			*c = (uint8_t) ((*c + 1) % 3);
			if (*c) drum_trigger(drum_sel, *c == 2 ? 100 : 62);
		}
		if (x_hold) { drum_random_new(); drum_random_apply(); say("RANDOM ROLL!"); }
		break;
	case S_SEQ:
		if (in->pressed & PAD_CROSS) {
			int st = seq_cursor % TS.len;
			for (int i = 0; i < SEQ_POLY; i++) if (SQ[st][i] >= 0) listen_id[i] = synth_seq_on(SQ[st][i] + TS.transpose, 100);
		}
		break;
	}
	if (!(in->down & PAD_CROSS)) for (int i = 0; i < SEQ_POLY; i++) if (listen_id[i] >= 0) { synth_seq_off(listen_id[i]); listen_id[i] = -1; }
	if (sect == S_HOME) return;

	int np = sect_npages[sect];
	if (in->pressed & PAD_R1) { page_of[sect] = (page_of[sect] + 1) % np; val_of[sect] = 0; }
	if (in->pressed & PAD_L1) { page_of[sect] = (page_of[sect] + np - 1) % np; val_of[sect] = 0; }
	if (drm && page_of[S_DRM] == PG_DRM_STEPS) { pad_drum_grid(in); return; }
	if (sect == S_SEQ && entry_held && repeat_ud(in)) { seq_entry_len(entry_len + ((in->down & PAD_UP) ? 1 : -1)); return; }
	const Page *pg = &sect_pages[sect][page_of[sect]];
	int n = 0; while (n < 4 && pg->v[n] != V_NONE) n++;
	if (!n) return;
	/* LEFT / RIGHT past the last (first) value turn the page: the encoder needs no page control */
	if (in->pressed & PAD_RIGHT) {
		if (val_of[sect] + 1 < n) val_of[sect]++;
		else if (np > 1) { page_of[sect] = (page_of[sect] + 1) % np; val_of[sect] = 0; return; }
		else val_of[sect] = 0;
	}
	if (in->pressed & PAD_LEFT) {
		if (val_of[sect] > 0) val_of[sect]--;
		else if (np > 1) {
			page_of[sect] = (page_of[sect] + np - 1) % np;
			const Page *q = &sect_pages[sect][page_of[sect]]; int m = 0; while (m < 4 && q->v[m] != V_NONE) m++;
			val_of[sect] = m ? m - 1 : 0; return;
		} else val_of[sect] = n - 1;
	}
	if (val_of[sect] >= n) val_of[sect] = 0;
	if (repeat_ud(in)) {
		int fast = rep_t == 3 ? 2 : 1;
		val_change(pg->v[val_of[sect]], ((in->down & PAD_UP) ? 1 : -1) * fast);
	}
}

/* ---- drawing ---- */
static void dashed_h(int x0, int x1, int y, uint32_t c) { for (int x = x0; x < x1; x += 6) gfx_line(x, y, x + 2, y, c); }

static void draw_wave(int x, int y, int w, int h, uint32_t c) {
	const Patch *p = &synth_patch;
	int mid = y + h / 2, a = h / 2 - 1, px = x, py = mid;
	for (int i = 1; i <= 32; i++) {
		int ph = i * 256 / 32, ny;
		int s = sin256[ph & 255] * a / 4096;
		int saw = a - (ph * 2 * a / 256), sq = ph < 128 ? -a : a, tri = ph < 128 ? a - ph * 4 * a / 256 : -3 * a + ph * 4 * a / 256;
		if (p->eng == ENG_WAVES) {
			int k = p->var; ny = mid - (k == 0 ? sq : k == 1 ? s : k == 2 ? saw : tri);
		} else if (p->eng == ENG_8BIT) {
			switch (p->var) {
			case 0: ny = mid - (ph < 32 ? a : -a); break;
			case 1: ny = mid - (ph < 64 ? a : -a); break;
			case 2: ny = mid - sq; break;
			case 3: ny = mid - (tri / (a / 4 + 1)) * (a / 4 + 1); break;
			default: ny = mid + ((i * 37) % 9 - 4) * a / 4; break;
			}
		} else {
			int depth = p->sh[1] * a / 100;
			ny = mid - (sin256[(ph + depth * sin256[(ph * (p->var == 1 ? 3 : 1)) & 255] / 4096) & 255] * a / 4096);
		}
		gfx_line(px, py, x + i * w / 32, ny, c);
		px = x + i * w / 32; py = ny;
	}
}

static void draw_header(const char *page, const char *info, int npages, int pg) {
	char s[40];
	if (sys_ms < toast_until) {
		gfx_fill(4, 2, GFX_W - 8, 19, 0x203040);
		gfx_stroke_text(8, 5, toast, 9, 13, COL_WHITE);
	} else if (sect == S_HOME) gfx_stroke_text(6, 5, "WZE GROOVEBOX 1.2.2", 9, 13, COL_WHITE);
	else { sprintf(s, "%s > %s", sect_short[sect], page); gfx_stroke_text(6, 5, s, 9, 13, COL_WHITE); }
	if (info && sys_ms >= toast_until) gfx_text_r(GFX_W - 6, 8, info, COL_GREY);
	gfx_line(4, 22, GFX_W - 5, 22, COL_GREY);
	for (int i = 0; i < npages; i++) {
		int x = 8 + i * 12;
		if (i == pg) gfx_fill(x, 25, 8, 3, COL_WHITE); else gfx_rect(x, 25, 8, 3, COL_GREY);
	}
	{   /* 1.2: the selected track, in its colour, on every screen */
		int tx = 8 + npages * 12 + (npages ? 8 : 0);
		gfx_fill(tx, 25, 6, 6, trk_col[cur_track]);
		gfx_text(tx + 10, 24, track_names[cur_track], trk_col[cur_track]);
	}
	int x = GFX_W - 6;
	if (midimap_enc_mode >= 0) {           /* WZE-50 encoder: which way the knob moves the cursor */
		int cx = x - 4, cy = 29;
		if (midimap_enc_mode) { gfx_line(cx - 4, cy, cx + 4, cy, COL_WHITE); gfx_line(cx - 4, cy, cx - 2, cy - 2, COL_WHITE);
			gfx_line(cx - 4, cy, cx - 2, cy + 2, COL_WHITE); gfx_line(cx + 4, cy, cx + 2, cy - 2, COL_WHITE); gfx_line(cx + 4, cy, cx + 2, cy + 2, COL_WHITE); }
		else { gfx_line(cx, cy - 4, cx, cy + 4, COL_WHITE); gfx_line(cx, cy - 4, cx - 2, cy - 2, COL_WHITE);
			gfx_line(cx, cy - 4, cx + 2, cy - 2, COL_WHITE); gfx_line(cx, cy + 4, cx - 2, cy + 2, COL_WHITE); gfx_line(cx, cy + 4, cx + 2, cy + 2, COL_WHITE); }
		x -= 16;
	}
	if (input_midi_link()) {
		int hot = sys_ms - input_midi_last_ms() < 150;
		gfx_text_r(x, 26, "MIDI", hot ? COL_SQR : COL_DIM + 0x303030); x -= 40;
	}
	if (drum_run) { gfx_text_r(x, 26, "DRM", COL_TRI); x -= 30; }
	if (seq_run)  { gfx_text_r(x, 26, "SEQ", COL_CRS); x -= 30; }
	if (loop_run) { gfx_text_r(x, 26, "LOOP", COL_SQR); x -= 38; }
	if (rec_on || drec_on || loop_rec) { gfx_text_r(x, 26, "REC", COL_CIR); x -= 30; }
	if (drums_busy()) gfx_text_r(x, 26, "...", COL_GREY);

}

static void draw_cells(const Page *pg, int sel) {
	for (int i = 0; i < 4; i++) {
		int id = pg->v[i], x = 6 + i * 90, y = 178;
		if (id == V_NONE) continue;
		char s[16];
		val_fmt(id, s);
		int ok = val_ok(id);
		uint32_t c = ok ? face_col[i] : COL_DIM + 0x303030;
		if (i == sel) gfx_rect(x - 2, y - 2, 88, 40, ok ? COL_WHITE : COL_GREY);
		gfx_text(x + 2, y + 2, val_label(id), ok ? COL_GREY + 0x303030 : COL_DIM + 0x303030);
		int w = 10;
		while (w > 4 && gfx_stroke_width(s, w) > 82) w--;
		gfx_stroke_text(x + 2, y + 15, s, w, 16, c);
	}
}

static int is_black(int k) { int n = (53 + k) % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

static void draw_keyboard(int y, int h) {
	for (int k = 0; k < 32; k++) {
		int blk = is_black(k);
		int note = 53 + k + 12 * synth_octave, on = synth_note_held(note);
		int kx = 6 + k * 11, kh = blk ? h * 6 / 10 : h;
		if (on) gfx_fill(kx + 1, y + 1, 9, kh - 2, blk ? COL_SQR : COL_TRI);
		gfx_rect(kx, y, 10, kh, blk ? COL_GREY : COL_DIM + 0x404040);
	}
}

static void draw_env(int x, int y, int w, int h) {
	const Patch *p = &synth_patch;
	int a = 6 + p->att * w / 400, d = 6 + p->dec * w / 400, r = 6 + p->rel * w / 400;
	int yb = y + h, yt = y, sl = yb - h * p->sus / 100;
	int sus_w = w - a - d - r; if (sus_w < 10) sus_w = 10;
	int xa = x + a, xd = xa + d, xs = xd + sus_w, xr = xs + r;
	dashed_h(x, x + w, yb, COL_DIM + 0x303030);
	gfx_line(x, yb, xa, yt, face_col[0]); gfx_line(xa, yt, xd, sl, face_col[1]);
	gfx_line(xd, sl, xs, sl, face_col[2]); gfx_line(xs, sl, xr, yb, face_col[3]);
	int lv = synth_env_now();
	gfx_rect(x + w + 8, yb - 4 - (h - 8) * lv / 0x7fff, 8, 8, COL_WHITE);
	gfx_line(x + w + 4, yt, x + w + 4, yb, COL_GREY);
}

/* SOUNDS > TRACK: the chord one key plays (drawn from the notes) or the track's settings */
static void draw_track_page(void) {
	int t = synth_trk;
	gfx_stroke_text(12, 36, syn_names[t], 10, 16, trk_col[cur_track]);
	if (t != TB_CHORD) {
		gfx_text(12, 64, t == TB_BASS ? "BASS: MONO + GLIDE BY DEFAULT" : "LEAD", COL_GREY);
		gfx_text(12, 80, "CHORD TYPES ARE ON THE CHORDS TRACK", COL_DIM + 0x404040);
	} else {
		int root = 60 + seq_play_root();                       /* the chord on the scale's root */
		int8_t nt[3]; int c = synth_chord_notes(root, trk_chord[t], nt);
		char s[32]; sprintf(s, "%s ON %s", chord_names[trk_chord[t]], root_names[root % 12]);
		gfx_text(12, 62, s, COL_GREY);
		for (int k = 0; k < 25; k++) {                         /* two octaves from the root, the chord lit */
			int n = root + k, pc = n % 12, blk = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10, on = 0;
			for (int i = 0; i < c; i++) if (nt[i] == n) on = 1;
			int x = 12 + k * 13, h = blk ? 34 : 54;
			if (on) gfx_fill(x + 1, 80, 11, h - 2, trk_col[cur_track]);
			gfx_rect(x, 79, 12, h, blk ? COL_GREY : COL_DIM + 0x404040);
		}
		gfx_text(12, 140 - 4, "ONE KEY = THE WHOLE CHORD", COL_DIM + 0x404040);
	}
	char r[32]; int np = synth_trk_poly(t);
	sprintf(r, "%d %s AT ONCE", np, t == TB_CHORD ? (np == 1 ? "CHORD" : "CHORDS") : (np == 1 ? "NOTE" : "NOTES"));
	gfx_text(200, 36, r, COL_GREY);
	gfx_text(200, 48, "DETUNE / FM HALVE IT", COL_DIM + 0x404040);
}

static void draw_sounds(void) {
	const Page *pg = &snd_pages[page_of[S_SND]];
	char info[24]; sprintf(info, "%s%s", synth_patch.name, synth_changed ? "*" : "");
	draw_header(pg->name, info, 5, page_of[S_SND]);
	switch (page_of[S_SND]) {
	case 0: draw_env(20, 44, 300, 90); break;
	case 1:
		draw_wave(20, 40, 140, 70, COL_WHITE);
		for (int i = 0; i < 4; i++) {
			int ok = shape_ok[synth_patch.eng][i], x = 190 + i * 40, hgt = synth_patch.sh[i] * 80 / 100;
			gfx_rect(x, 40, 24, 82, ok ? COL_GREY : COL_DIM);
			if (ok) gfx_fill(x + 1, 121 - hgt, 22, hgt, face_col[i]); else gfx_text_c(x + 12, 76, "-", COL_DIM + 0x303030);
		}
		gfx_text(20, 118, synth_patch.eng == ENG_FM ? "FM: SPU PITCH MODULATION" : "NO FILTER ON PS1: TONE = BRIGHTNESS", COL_DIM + 0x404040);
		break;
	case 2:
		draw_wave(20, 40, 160, 80, COL_WHITE);
		gfx_stroke_text(200, 44, var_names[synth_patch.eng][synth_patch.var], 10, 16, COL_WHITE);
		gfx_text(200, 70, eng_names[synth_patch.eng], COL_GREY);
		if (synth_patch.mono) gfx_text(200, 86, "MONO + GLIDE", COL_CIR);
		gfx_fill(200, 104, synth_patch.lvl * 140 / 100, 6, COL_SQR);
		break;
	case PG_SND_TRACK: draw_track_page(); break;
	default:
		gfx_stroke_text(12, 34, synth_patch.name, 10, 16, trk_col[cur_track]);
		gfx_text(12, 56, "SHIFT+WHITE = PRESET  SHIFT+BLACK = USER", COL_DIM + 0x404040);
		for (int i = 0; i < NUM_PRESETS; i++)
			gfx_text(12 + (i / 7) * 112, 70 + (i % 7) * 9, synth_presets[i].name, i == synth_preset_idx ? COL_WHITE : COL_GREY);
		gfx_text(250, 76, "USER", COL_GREY);
		for (int i = 0; i < NUM_USER; i++) {
			int x = 250 + (i % 7) * 15, y = 90 + (i / 7) * 12;
			if (synth_user_used(i)) gfx_fill(x, y, 11, 8, COL_SQR); else gfx_rect(x, y, 11, 8, COL_DIM + 0x303030);
		}
		break;
	}
	if (page_of[S_SND] != PG_SND_TRACK || synth_trk != TB_CHORD) draw_keyboard(140, 30);
	draw_cells(pg, val_of[S_SND]);
}

/* ---- FX: the hologram ---- */
static int tri_wave(int a) { a &= 255; return a < 128 ? a - 64 : 192 - a; }

static void draw_fx(void) {
	const Page *pg = &fx_pages[page_of[S_FX]];
	draw_header(pg->name, cloud_freeze ? "FREEZE" : spu_reverb_name(rv_type), 3, page_of[S_FX]);
	gfx_stroke_text(12, 36, cloud_mode_names[cloud.mode], 12, 20, cloud.mode ? COL_WHITE : COL_GREY);
	gfx_text(12, 62, cloud_mode_help[cloud.mode], COL_DIM + 0x404040);
	char s[32];
	sprintf(s, "INTO %s", spu_reverb_name(rv_type));
	gfx_text(12, 78, s, COL_GREY);
	int8_t n[8]; int c = synth_held_notes(n, 8);
	gfx_text(12, 94, "NOTES", COL_DIM + 0x404040);
	for (int i = 0; i < c && i < 6; i++) { sprintf(s, "%s%d", root_names[n[i] % 12], n[i] / 12 - 1); gfx_text(60 + i * 30, 94, s, COL_GREY); }
	gfx_text(12, 150, "X BURST  SQR FREEZE  CIR DICE", COL_DIM + 0x404040);
	gfx_text(12, 162, "SHIFT+WHITE SPACE  SHIFT+BLACK MODE", COL_DIM + 0x404040);
	int cx = 280, cy = 98;
	int fb = cloud_freeze ? 100 : rv_push;
	int rings = 3 + fb / 20;
	uint32_t rc = cloud_freeze ? COL_SQR : COL_CRS;
	for (int r = 0; r < rings; r++) {
		int rad = 10 + r * (66 / rings) + (int) ((frame * (cloud_freeze ? 0 : 1) + r * 7) % 9);
		int k = rv_type ? 40 + rv_wet * 2 - r * 18 : 20;
		gfx_circle(cx, cy, rad, gfx_scale(rc, clampi(k, 20, 255)));
	}
	for (int i = 0; i < CLOUD_NPART; i++) {
		CloudPart *p = &cloud_part[i];
		if (p->life <= 0) continue;
		int d = (64 - p->life) + 8;
		int x = cx + tri_wave(p->ang) * d / 64, y = cy + tri_wave(p->ang + 64) * d / 64;
		int sz = 1 + p->size / 2;
		gfx_fill(x - sz / 2, y - sz / 2, sz, sz, gfx_scale(p->col, clampi(p->life * 4, 0, 256)));
	}
	draw_cells(pg, val_of[S_FX]);
}

/* ---- SEQ ---- */
static void draw_seq_grid(int x0, int y0, int w, int h) {
	int L = TS.len, lo = 127, hi = 0;
	for (int s = 0; s < L; s++) for (int i = 0; i < SEQ_POLY; i++) if (SQ[s][i] >= 0) { if (SQ[s][i] < lo) lo = SQ[s][i]; if (SQ[s][i] > hi) hi = SQ[s][i]; }
	if (lo > hi) { lo = 53; hi = 77; }
	if (hi - lo < 12) { int m = (lo + hi) / 2; lo = m - 6; hi = m + 6; }
	int cw = w / L; if (cw > 14) cw = 14;
	int rows = hi - lo + 1, rh = h / rows; if (rh < 2) rh = 2; if (rh > 8) rh = 8;
	int gh = rh * rows;
	for (int s = 0; s <= L; s++) gfx_line(x0 + s * cw, y0, x0 + s * cw, y0 + gh, (s % 4) ? COL_DIM : COL_DIM + 0x202020);
	gfx_rect(x0 + (seq_cursor % L) * cw, y0 - 3, cw, gh + 6, COL_WHITE);
	if (seq_run && SSTEP >= 0) gfx_fill(x0 + SSTEP * cw, y0 + gh + 4, cw, 3, COL_CRS);
	for (int s = 0; s < L; s++) for (int i = 0; i < SEQ_POLY; i++) {
		int nn = SQ[s][i];
		if (nn < 0) continue;
		int y = y0 + (hi - nn) * rh, len = SQL[s][i];
		int ww = len * cw - 2; if (s + len > L) ww = (L - s) * cw - 2;
		gfx_fill(x0 + s * cw + 1, y, ww, rh > 2 ? rh - 1 : rh, (seq_run && s == SSTEP) ? COL_WHITE : face_col[i + 1]);
	}
	char t[24]; sprintf(t, "%d NOTES", seq_count());
	gfx_text_r(x0 + w, y0 + gh + 10, t, COL_DIM + 0x404040);
}

static void draw_order(int x0, int y0, int mode, int amt, int L) {
	int8_t o[SEQ_STEPS * 4];
	int cw = 320 / L; if (cw > 12) cw = 12;
	seq_preview(mode, amt, L, o, L * 4);
	for (int r = 0; r < 4; r++) for (int t = 0; t < L; t++) {
		int st = o[r * L + t];
		gfx_fill(x0 + st * cw + 1, y0 + r * 28 + t * 24 / L, cw - 2, 3, r == 0 ? COL_WHITE : gfx_grey(170 - r * 30));
	}
	gfx_text(x0, y0 + 116, "THE NEXT 4 LOOPS: ACROSS = STEP, DOWN = TIME", COL_DIM + 0x404040);
}

static void draw_scale(int x0, int y0) {
	int root = seq_play_root();
	uint16_t m = scale_mask[sp.scale];
	for (int i = 0; i < 13; i++) {
		int n = (root + i) % 12, blk = n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
		int x = x0 + i * 24, in = (m >> (i % 12)) & 1;
		gfx_rect(x, y0, 20, blk ? 30 : 46, blk ? COL_GREY : COL_DIM + 0x404040);
		if (in) gfx_fill(x + 6, y0 + (blk ? 18 : 34), 8, 8, i % 12 == 0 ? COL_CIR : COL_WHITE);
		gfx_text_c(x + 10, y0 + 52, root_names[n], in ? COL_GREY : COL_DIM + 0x303030);
	}
	if (sp.drift) gfx_text(x0, y0 + 74, "ROOT DRIFTS AS IT PLAYS", COL_DIM + 0x404040);
}

/* LOOP: the loop as a strip, a dot per note (colour = the pass it was played in), the playhead */
static void draw_loop(void) {
	int x0 = 16, y0 = 40, w = 336, h = 100, len = seq_loop_len();
	int lo = 127, hi = 0;
	for (int i = 0; i < loop_n; i++) if ((loop_ev[i].flags & 0x80) && loop_ev[i].trk != LT_DRUM) { int n = loop_ev[i].note; if (n < lo) lo = n; if (n > hi) hi = n; }
	if (lo > hi) { lo = 48; hi = 72; }
	if (hi - lo < 12) { int m = (lo + hi) / 2; lo = m - 6; hi = m + 6; }
	gfx_rect(x0, y0, w, h, COL_DIM + 0x303030);
	for (int b = 1; b < loop_bars; b++) gfx_line(x0 + b * w / loop_bars, y0, x0 + b * w / loop_bars, y0 + h, COL_GREY);
	for (int q = 1; q < loop_bars * 4; q++) if (q % 4) gfx_fill(x0 + q * w / (loop_bars * 4), y0 + h - 3, 1, 3, COL_GREY);
	int maxpass = 0;
	for (int i = 0; i < loop_n; i++) if ((loop_ev[i].flags & 127) > maxpass) maxpass = loop_ev[i].flags & 127;
	for (int i = 0; i < loop_n; i++) {
		const LoopEv *e = &loop_ev[i];
		if (!(e->flags & 0x80) || e->pos >= len) continue;
		int nn = e->trk == LT_DRUM ? lo : e->note;                 /* drum hits along the bottom */
		int x = x0 + (int) e->pos * w / len, y = y0 + h - 6 - (nn - lo) * (h - 12) / (hi - lo);
		int last = (e->flags & 127) == maxpass;
		int tr = e->trk == LT_DRUM ? TR_DRUM : e->trk + 1;
		gfx_fill(x - 2, y - 2, 5, 5, loop_mute ? COL_GREY : last ? COL_WHITE : trk_col[tr]);
	}
	if (loop_run) {
		int px = x0 + loop_pos * w / len;
		gfx_line(px, y0 - 4, px, y0 + h + 4, loop_rec ? COL_CIR : COL_SQR);
	}
	char s[48];
	sprintf(s, "%d BAR%s  %d NOTES  %s", loop_bars, loop_bars > 1 ? "S" : "", loop_n / 2,
	        loop_rec ? "REC: PLAY, IT LOOPS" : loop_run ? "PLAYING" : "SQUARE = REC");
	gfx_text(x0, y0 + h + 10, s, loop_rec ? COL_CIR : COL_GREY);
	if (loop_n >= LOOP_MAX) gfx_text_r(x0 + w, y0 + h + 10, "FULL", COL_CIR);
}

static void draw_looper(void) {
	const Page *pg = &loop_pages[0];
	char info[32]; sprintf(info, "BPM %d", sp.bpm);
	draw_header(pg->name, info, 1, 0);
	draw_loop();
	/* the takes: notes per track, in the track colours */
	for (int tr = 0; tr < NTRACK; tr++) {
		char s[20]; sprintf(s, "%s %d", track_names[tr], loop_count(loop_track(tr)));
		gfx_text(16 + tr * 86, 164, s, tr == cur_track ? trk_col[tr] : gfx_scale(trk_col[tr], 150));
	}
	draw_cells(pg, val_of[S_LOOP]);
}

static void draw_seq(void) {
	const Page *pg = &seq_pages[page_of[S_SEQ]];
	char info[32]; sprintf(info, "BPM %d", sp.bpm);
	draw_header(pg->name, info, 3, page_of[S_SEQ]);
	switch (page_of[S_SEQ]) {
	case PG_SEQ_PLAY:  draw_order(20, 40, TS.mode, TS.amt, TS.len); break;
	case PG_SEQ_SCALE: draw_scale(20, 44); break;
	default:           draw_seq_grid(20, 38, 330, 110); break;
	}
	if (rec_on) gfx_text(20, 164, seq_run ? "REC: PLAY ALONG" : "REC: STEP ENTRY AT THE CURSOR", COL_CIR);
	if (entry_held) { char s[24]; sprintf(s, "LENGTH %d (UP/DOWN)", entry_len); gfx_text(240, 164, s, COL_CIR); }
	draw_cells(pg, val_of[S_SEQ]);
}

/* ---- DRUM ---- */
static void draw_drum_grid(int x0, int y0) {
	int L = sp.drum_len, cw = 300 / L; if (cw > 16) cw = 16;
	uint32_t fl = drum_flash;
	for (int d = 0; d < NDRUM; d++) {
		int y = y0 + d * 15, sel = d == drum_sel;
		gfx_text(x0, y + 3, drum_short[d], (fl >> d) & 1 ? COL_WHITE : sel ? COL_GREY + 0x404040 : COL_GREY);
		if (sel) gfx_rect(x0 + 38, y, L * cw + 2, 14, COL_GREY);
		for (int s = 0; s < L; s++) {
			int x = x0 + 40 + s * cw, v = dpat[d][s];
			uint32_t c = (drum_run && s == drum_step) ? COL_WHITE : face_col[d & 3];
			if (v == 2) gfx_fill(x + 1, y + 2, cw - 2, 10, c);
			else if (v == 1) gfx_fill(x + cw / 2 - 2, y + 5, 4, 4, c);
			else if (s % 4 == 0) gfx_fill(x + cw / 2, y + 7, 1, 1, COL_GREY);
		}
	}
	int cs = seq_cursor % L;
	gfx_rect(x0 + 40 + cs * cw, y0 - 2, cw, NDRUM * 15 + 2, COL_WHITE);
	if (drum_run && drum_step >= 0) gfx_fill(x0 + 40 + drum_step * cw, y0 + NDRUM * 15 + 2, cw, 3, COL_TRI);
}

static void draw_kit(int x0, int y0) {
	uint32_t fl = drum_flash;
	for (int d = 0; d < NDRUM; d++) {
		int x = x0 + d * 42, h = 20 + drum.decay[d] * 70 / 100;
		int on = (fl >> d) & 1;
		if (on) gfx_fill(x, y0 + 100 - h, 30, h, face_col[d & 3]); else gfx_rect(x, y0 + 100 - h, 30, h, d == drum_sel ? COL_WHITE : COL_GREY);
		int ty = y0 + 100 - h + (100 - drum.tune[d]) * h / 100;
		gfx_line(x - 3, ty, x + 33, ty, COL_WHITE);
		gfx_text_c(x + 15, y0 + 106, drum_short[d], d == drum_sel ? COL_WHITE : COL_GREY);
	}
}

/* DRUM STEPS: all 8 drums small on top, the chosen drum in big steps below */
static void draw_drum_steps(void) {
	int L = sp.drum_len, cs = seq_cursor % L;
	uint32_t fl = drum_flash;
	/* the overview */
	int ow = 320 / L; if (ow > 10) ow = 10;
	for (int d = 0; d < NDRUM; d++) {
		int y = 33 + d * 10, sel = d == drum_sel;
		gfx_text(8, y - 2, drum_short[d], sel ? COL_WHITE : (fl >> d) & 1 ? COL_GREY + 0x303030 : COL_DIM + 0x404040);
		for (int s = 0; s < L; s++) {
			int v = dpat[d][s], x = 44 + s * ow;
			if (v) gfx_fill(x, y, ow - 2, v == 2 ? 5 : 3, (drum_run && s == drum_step) ? COL_WHITE : sel ? face_col[d & 3] : COL_GREY);
			else if (s % 4 == 0) gfx_fill(x, y + 2, 1, 1, COL_DIM + 0x303030);
		}
	}
	if (drum_run && drum_step >= 0) gfx_line(44 + drum_step * ow, 31, 44 + drum_step * ow, 31 + NDRUM * 10, COL_GREY);
	/* the chosen drum: 16 big steps per row (2 rows for 17..32) */
	gfx_stroke_text(8, 116, drum_names[drum_sel], 9, 14, (fl >> drum_sel) & 1 ? COL_WHITE : face_col[drum_sel & 3]);
	gfx_text_r(GFX_W - 8, 120, "UP/DOWN = DRUM", COL_DIM + 0x404040);
	for (int s = 0; s < L; s++) {
		int r = s / 16, c = s % 16, x = 8 + c * 22, y = 136 + r * 36, v = dpat[drum_sel][s];
		int play = drum_run && s == drum_step;
		uint32_t col = face_col[drum_sel & 3];
		if (v == 2) gfx_fill(x, y, 19, 24, play ? COL_WHITE : col);
		else if (v == 1) { gfx_fill(x + 4, y + 7, 11, 11, play ? COL_WHITE : col); gfx_rect(x, y, 19, 24, COL_DIM + 0x303030); }
		else gfx_rect(x, y, 19, 24, play ? COL_WHITE : (c % 4 == 0) ? COL_GREY : COL_DIM + 0x303030);
		if (s == cs) gfx_rect(x - 2, y - 2, 23, 28, COL_WHITE);
		if (c % 4 == 0) { char n[4]; sprintf(n, "%d", s + 1); gfx_text(x + 2, y + 26, n, COL_DIM + 0x404040); }
	}
	char s[40];
	sprintf(s, "STEP %d/%d  %s", cs + 1, L, dpat[drum_sel][cs] == 2 ? "ACCENT" : dpat[drum_sel][cs] ? "HIT" : "OFF");
	gfx_text(8, (L > 16 ? 210 : 182), s, COL_GREY);
	if (drec_on) gfx_text_r(GFX_W - 8, (L > 16 ? 210 : 182), "REC: PLAY DRUMS ON THE PLAY PAGE", COL_CIR);
}

static void draw_drum(void) {
	const Page *pg = &drm_pages[page_of[S_DRM]];
	char info[32]; sprintf(info, "%s  BPM %d", drum_kits[drum.kit].name, sp.bpm);
	draw_header(pg->name, info, 5, page_of[S_DRM]);
	switch (page_of[S_DRM]) {
	case PG_DRM_MODE: draw_order(20, 40, sp.drum_mode, sp.drum_amt, sp.drum_len); break;
	case PG_DRM_KIT: case PG_DRM_TYPE:
		draw_kit(20, 38);
		if (page_of[S_DRM] == PG_DRM_TYPE) gfx_text(20, 164, drum_names[drum_sel], COL_WHITE);
		break;
	default: draw_drum_steps(); return;
	}
	if (drec_on) gfx_text(14, 164, "REC: PLAY THE DRUMS ON THE WHITE KEYS", COL_CIR);
	draw_cells(pg, val_of[S_DRM]);
}

static void draw_settings(void) {
	const Page *pg = &set_pages[page_of[S_SET]];
	draw_header(pg->name, NULL, 3, page_of[S_SET]);
	if (page_of[S_SET] == PG_SET_MIDI) {
		static const char *const step[3] = { "X = LEARN A KEYBOARD", "PRESS THE LOWEST KEY", "PRESS SHIFT KEY/PEDAL" };
		gfx_stroke_text(20, 40, step[midimap_learn], 8, 14, midimap_learn ? COL_CIR : COL_WHITE);
		if (midimap_learn == 2) gfx_text(20, 64, "X = KEEP THE WZE-50 SHIFT", COL_GREY);
		gfx_text(20, 90, "CHANNEL: WHICH CHANNEL PLAYS", COL_DIM + 0x404040);
		gfx_text(20, 104, "KEY 1: YOUR LOWEST KEY", COL_DIM + 0x404040);
		gfx_text(20, 118, "SHIFT + KEY: THE SHORTCUTS", COL_DIM + 0x404040);
		if (input_midi_link()) gfx_text(20, 140, sys_ms - input_midi_last_ms() < 300 ? "MIDI IN: NOTE" : "MIDI IN: LINKED", COL_SQR);
		else gfx_text(20, 140, "MIDI IN: NOTHING YET", COL_GREY);
		draw_cells(pg, val_of[S_SET]);
		return;
	}
	gfx_text(20, 44, "MASTER", COL_GREY);  gfx_fill(20, 56, master * 3, 10, COL_TRI);
	gfx_text(20, 76, "SYNTH", COL_GREY);   gfx_fill(20, 88, synth_level * 3, 10, COL_CIR);
	gfx_text(20, 108, "DRUMS", COL_GREY);  gfx_fill(20, 120, drum.level * 3, 10, COL_CRS);
	draw_cells(pg, val_of[S_SET]);
}

static void draw_home(void) {
	draw_header("", NULL, 0, 0);
	for (int i = 0; i < NTILE; i++) {
		int x = 8 + (i % 3) * 120, y = 36 + (i / 3) * 62, sel = i == home_sel;
		gfx_rect(x, y, 112, 54, sel ? COL_WHITE : COL_DIM + 0x303030);
		gfx_stroke_text(x + 6, y + 8, sect_names[tiles[i]], tiles[i] == S_SET ? 7 : 10, 16, sel ? face_col[i % 4] : COL_GREY);
		gfx_text(x + 6, y + 34, tile_desc[i], sel ? COL_GREY + 0x303030 : COL_DIM + 0x303030);
	}
	char s[48];
	if (cur_track == TR_DRUM) sprintf(s, "DRUM: %s", drum_kits[drum.kit].name);
	else if (synth_octave) sprintf(s, "%s: %s%s  OCT %+d", track_names[cur_track], synth_patch.name, synth_changed ? "*" : "", synth_octave);
	else sprintf(s, "%s: %s%s", track_names[cur_track], synth_patch.name, synth_changed ? "*" : "");
	gfx_text(8, 166, s, trk_col[cur_track]);
	draw_keyboard(180, 30);
}

/* ---- TRACKS: the four tracks, one row each (1.2; 1.2.1: values at the bottom) ---- */
static void draw_tracks(void) {
	char info[24]; sprintf(info, "BPM %d", sp.bpm);
	draw_header("MIX", info, 1, 0);
	for (int tr = 0; tr < NTRACK; tr++) {
		int y = 35 + tr * 35, sel = tr == cur_track, t = TR_SYN(tr);
		int mute = tr == TR_DRUM ? sp.mute_d : ts[t].mute;
		int rev  = tr == TR_DRUM ? drum.send : trk_rev[t];
		int vol  = tr == TR_DRUM ? drum.level : trk_patch[t].lvl;
		uint32_t col = mute ? COL_GREY : trk_col[tr];
		if (sel) gfx_rect(2, y - 2, GFX_W - 4, 33, COL_WHITE);                 /* the selection frame */
		gfx_fill(6, y, 4, 29, col);
		gfx_stroke_text(16, y + 1, track_names[tr], 7, 11, col);
		char s[32]; int ln = loop_count(loop_track(tr));
		if (tr == TR_DRUM) snprintf(s, sizeof s, "%s", drum_kits[drum.kit].name);
		else if (t == TB_CHORD) snprintf(s, sizeof s, "%s %s", trk_patch[t].name, chord_names[trk_chord[t]]);
		else snprintf(s, sizeof s, "%s", trk_patch[t].name);
		gfx_text(16, y + 15, s, COL_GREY);
		if (ln) { char l[16]; sprintf(l, "LOOP %d", ln); gfx_text(92, y + 3, l, COL_SQR); }
		/* the pattern: every step (narrow when longer than 16), the step playing outlined */
		int len = tr == TR_DRUM ? sp.drum_len : ts[t].len, ps = tr == TR_DRUM ? drum_step : synth_step[t];
		int run = tr == TR_DRUM ? drum_run : seq_run;
		int cw = 176 / len; if (cw > 11) cw = 11;
		for (int st = 0; st < len; st++) {
			int x = 150 + st * cw, hgt = 3, on = 0;
			if (tr == TR_DRUM) { for (int d = 0; d < NDRUM; d++) if (dpat[d][st]) { on++; if (dpat[d][st] == 2) on++; } hgt = on ? 6 + on * 3 : 3; }
			else for (int i = 0; i < SEQ_POLY; i++) if (sq[t][st][i] >= 0) { on = 1; hgt = 8 + (sq[t][st][i] % 12) * 2; }
			if (hgt > 27) hgt = 27;
			gfx_fill(x, y + 28 - hgt, cw - 2, hgt, on ? col : COL_DIM + 0x202020);
			if (run && ps >= 0 && st == ps % len) gfx_rect(x - 1, y, cw, 29, COL_WHITE);
		}
		/* volume, mute, reverb, recording */
		gfx_rect(334, y + 2, 28, 6, COL_DIM + 0x303030);
		gfx_fill(335, y + 3, vol * 26 / 100, 4, COL_GREY);
		gfx_text(334, y + 12, "M", mute ? COL_SQR : COL_DIM + 0x303030);
		gfx_text(346, y + 12, "R", rev ? COL_WHITE : COL_DIM + 0x303030);
		if (sel && (loop_rec || rec_on || drec_on)) gfx_text(334, y + 21, "REC", COL_CIR);
	}
	draw_cells(&trk_pages[0], val_of[S_TRK]);
}

static void draw_keymap(void) {
	gfx_stroke_text(6, 5, "KEY MAP", 9, 13, COL_WHITE);
	gfx_text_r(GFX_W - 6, 8, sect == S_HOME ? "HOME" : sect_names[sect], COL_GREY);
	gfx_line(4, 22, GFX_W - 5, 22, COL_GREY);
	const char *l[14] = { 0 };
	int n = 0;
	l[n++] = "SHIFT + KEY 29 / 31   SEQ / DRUM PLAY";
	switch (sect) {
	case S_HOME: l[n++] = "SHIFT + KEY 1 / 32    OCTAVE DOWN / UP"; break;
	case S_SND:
		l[n++] = "SHIFT + KEY 1 / 32    OCTAVE DOWN / UP";
		l[n++] = "SHIFT + WHITE 3..19   PRESETS";
		l[n++] = "SHIFT + BLACK KEY     USER: TAP LOAD, HOLD SAVE"; break;
	case S_FX:
		l[n++] = "SHIFT + WHITE KEYS    SPACE (OFF, ROOM ... DELAY)";
		l[n++] = "SHIFT + BLACK 1..6    CLOUD MODE   7 = BURST";
		l[n++] = "SHIFT + KEY 32        FREEZE"; break;
	case S_SEQ:
		l[n++] = "SHIFT+1 PLAY  HOLD 2 CLEAR  3 REC";
		l[n++] = "SHIFT+5 PLAY PAGE  7 MODE  8 TRANSP  10 SCALE"; break;
	case S_LOOP:
		l[n++] = "SHIFT+1 LOOP PLAY  2 UNDO  3 REC"; break;
	case S_DRM:
		l[n++] = "SHIFT+1 PLAY  HOLD 2 CLEAR  3 REC  5 PLAY PAGE";
		l[n++] = "SHIFT+7 MODE  8 TYPE  10 STEPS (KEYS = STEPS)";
		l[n++] = "SHIFT+12 RANDOM  13 KIT   WHITE KEYS = DRUMS"; break;
	default: l[n++] = "NO KEY SHORTCUTS HERE"; break;
	}
	int nw = n;
	l[n++] = "";
	l[n++] = "PAD  L/R VALUE (PAST THE END = PAGE)  UP/DN CHANGE";
	l[n++] = "PAD  SELECT PLAY ALL  TRI HOME  L1/R1 PAGE  L2/R2 TRACK";
	l[n++] = "PAD  SQR REC (STEPS / LOOPER)  CIR UNDO / HOLD CLEAR";
	l[n++] = "PAD  START + L/R VOLUME, + X ALL OFF, + CIR WHOLE LOOP";
	if (sect == S_DRM) l[n++] = "STEPS: X HIT (HOLD RANDOM)  CIR STEP / HOLD ALL";
	if (sect == S_SEQ) l[n++] = "STEPS: X LISTEN  CIR STEP / HOLD ALL";
	if (sect == S_FX) l[n++] = "FX: X BURST (HOLD DICE)";
	if (sect == S_SND) l[n++] = "SOUNDS: X TEST NOTE";
	for (int i = 0; i < n; i++) gfx_text(10, 34 + i * 14, l[i], i < nw ? COL_WHITE : COL_GREY);
}

/* Status for the keyboard's screen (1.1): "where|what|value|flags", plain upper-case ASCII.
 * where = HOME / KEY MAP / "SND > ENV"..., what + value = the selected item (or a pop-up),
 * flags: P = something playing, R = recording. */
void screens_status(char *out, int max) {
	char where[20], what[24], val[24];
	where[0] = what[0] = val[0] = 0;
	int keymap = (pad_shift && !shift_used && sys_ms - pad_shift_ms > 350) ||
	             (key_shift && !shift_used && sys_ms - key_shift_ms > 350);
	if (keymap) strcpy(where, "KEY MAP");
	else if (sect == S_HOME) { snprintf(where, sizeof where, "HOME %s", track_names[cur_track]); strcpy(what, "SECTION"); strcpy(val, sect_names[tiles[home_sel]]); }
	else if (sect == S_TRK) {
		strcpy(where, "TRACKS"); snprintf(what, sizeof what, "%s", track_names[cur_track]);
		if (cur_track == TR_DRUM) snprintf(val, sizeof val, "%s", drum_kits[drum.kit].name);
		else snprintf(val, sizeof val, "%s", trk_patch[TR_SYN(cur_track)].name);
	} else {
		const Page *pg = &sect_pages[sect][page_of[sect]];
		snprintf(where, sizeof where, "%s %s>%s", track_names[cur_track], sect_short[sect], pg->name);
		if (sect == S_DRM && page_of[S_DRM] == PG_DRM_STEPS) {
			snprintf(what, sizeof what, "%s", drum_names[drum_sel]);
			snprintf(val, sizeof val, "STEP %d", seq_cursor % sp.drum_len + 1);
		} else {
			int id = pg->v[val_of[sect]];
			if (id != V_NONE) { snprintf(what, sizeof what, "%s", val_label(id)); val_fmt(id, val); }
		}
	}
	if (sys_ms < toast_until) { snprintf(what, sizeof what, "%s", toast); val[0] = 0; }
	char fl[3] = { 0, 0, 0 }; int nf = 0;
	if (seq_run || drum_run || loop_run) fl[nf++] = 'P';
	if (rec_on || drec_on || loop_rec) fl[nf++] = 'R';
	snprintf(out, max, "%s|%s|%s|%s", where, what, val, fl);
	for (char *c = out; *c; c++) {                       /* 7-bit, upper case */
		if (*c >= 'a' && *c <= 'z') *c -= 32;
		if ((unsigned char) *c >= 0x80) *c = '?';
	}
}

void screens_draw(void) {
	drum_keys_steps = sect == S_DRM && page_of[S_DRM] == PG_DRM_STEPS;
	loop_page = sect == S_LOOP;
	gfx_begin();
	int keymap = (pad_shift && !shift_used && sys_ms - pad_shift_ms > 350) ||
	             (key_shift && !shift_used && sys_ms - key_shift_ms > 350);
	if (held_user >= 0 && sys_ms - key_down_ms[user_keys[held_user]] > 600) {
		synth_user_save(held_user);
		char s[24]; sprintf(s, "SAVED TO U%d", held_user + 1); say(s);
		held_user = -1;
	}
	if (held_clear >= 0 && sys_ms - key_down_ms[1] > 600) {
		if (sect == S_DRM) { drum_clear(); say("DRUMS CLEARED"); } else { seq_clear(); seq_cursor = 0; say("SEQUENCE CLEARED"); }
		held_clear = -1;
	}
	if (keymap) draw_keymap();
	else switch (sect) {
	case S_HOME: draw_home(); break;
	case S_SND:  draw_sounds(); break;
	case S_FX:   draw_fx(); break;
	case S_SEQ:  draw_seq(); break;
	case S_DRM:  draw_drum(); break;
	case S_TRK:  draw_tracks(); break;
	case S_LOOP: draw_looper(); break;
	default:     draw_settings(); break;
	}
	if (!keymap) {
		gfx_line(4, 220, GFX_W - 5, 220, COL_DIM + 0x202020);
		const char *hint = "L/R VALUE  UP/DN CHANGE  SQR REC  CIR UNDO";
		if (sect == S_HOME) hint = "D-PAD SECTION  X OPEN  SELECT PLAY  L2/R2 TRACK";
		else if (sect == S_TRK) hint = "X OPEN  CIR UNDO LOOP  L2/R2 TRACK  SELECT PLAY";
		else if (sect == S_DRM && page_of[S_DRM] == PG_DRM_STEPS) hint = "L/R STEP UP/DN DRUM X HIT (HOLD RANDOM)";
		else if (sect == S_LOOP) hint = "SQR REC  CIR UNDO/HOLD CLEAR TAKE  X LOOP ONLY";
		else if (sect == S_SET && page_of[S_SET] == PG_SET_MIDI) hint = "X = LEARN: LOWEST KEY, THEN SHIFT";
		gfx_text(6, 225, hint, COL_GREY);
	}
#ifdef SHOWSTATUS   /* emulator check: the keyboard's status line at the top of the screen */
	{ char st[64]; screens_status(st, sizeof st); gfx_fill(0, 0, GFX_W, 12, 0x000000); gfx_text(2, 2, st, COL_WHITE); }
#endif
	if ((frame & 3) == 0) drum_flash = 0;
	cloud_age();
	gfx_end();
}
