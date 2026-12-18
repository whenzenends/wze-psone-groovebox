/* WZE Groovebox synth: the WZE-50 Studio's sound (WAVES / 8-BIT / FM engines, presets,
 * ADSR, mono + glide, hold, octave) rebuilt on the PS1 sound chip.
 * 1.2: three synth tracks, each with its own sound: BASS (1 note), CHORDS (3 notes: one key
 * = a whole chord), LEAD (2 notes). Each note uses a pair of SPU voices (main + partner). */
#pragma once
#include <stdint.h>

enum { ENG_WAVES, ENG_8BIT, ENG_FM, NUM_ENG };

typedef struct {
	uint8_t eng, var;                  /* engine, wave (variant) */
	uint8_t sh[4];                     /* the TONE page, 0..100 */
	uint8_t att, dec, sus, rel;        /* the ENV page, 0..100 */
	uint8_t mono, glide, lvl;          /* the VOICE page */
	char    name[12];
} Patch;

typedef struct {
	uint8_t key; const char *name; uint8_t eng, var; uint8_t sh[4]; uint8_t adsr[4];
} PresetDef;

#define NUM_PRESETS 14
#define NUM_USER    13
extern const PresetDef synth_presets[NUM_PRESETS];
extern const uint8_t   user_keys[NUM_USER];        /* black keys = user slots U1..U13 */
extern const char *const eng_names[NUM_ENG];
extern const uint8_t   eng_nvar[NUM_ENG];
extern const char *const var_names[NUM_ENG][5];
extern const char *const shape_names[NUM_ENG][4];
extern const uint8_t   shape_ok[NUM_ENG][4];       /* 0 = the PS1 has nothing for it (no filter etc.) */

/* 1.2: the synth tracks. synth_trk = the one being played and edited. */
enum { TB_BASS, TB_CHORD, TB_LEAD, NSYN };
extern const char *const syn_names[NSYN];
extern Patch   trk_patch[NSYN];
extern int8_t  trk_oct[NSYN];          /* -2..+2 */
extern uint8_t trk_hold[NSYN];
extern int     trk_preset[NSYN];       /* last preset loaded (-1 = user / edited) */
extern uint8_t trk_changed[NSYN];      /* the '*' after the name */
extern uint8_t trk_rev[NSYN];          /* reverb on / off */
extern uint8_t trk_chord[NSYN];        /* CHORDS: the chord type */
extern int     synth_trk;
#define synth_patch      (trk_patch[synth_trk])
#define synth_octave     (trk_oct[synth_trk])
#define synth_hold       (trk_hold[synth_trk])
#define synth_preset_idx (trk_preset[synth_trk])
#define synth_changed    (trk_changed[synth_trk])
extern uint8_t synth_level;            /* 0..100 (SETTINGS > VOLUME > SYNTH) */

#define NCHORD 10
extern const char *const chord_names[NCHORD];
int  synth_chord_notes(int root, int type, int8_t *out);   /* up to 3 notes */
int  synth_trk_notes(int trk, int root, int8_t *out);      /* the notes one key plays on a track */
int  synth_trk_poly(int trk);                             /* notes (CHORDS: chords) at once, 1.2.1 */

void synth_init(void);
void synth_load_preset(int i);         /* into the selected track */
void synth_load_preset_t(int trk, int i);
void synth_settings_changed(void);    /* after editing mono / glide */
void synth_user_save(int slot);
int  synth_user_load(int slot);        /* 0 = slot empty */
int  synth_user_used(int slot);
void synth_note(int on, int note, int vel);   /* live notes on the selected track (octave added here) */
void synth_note_t(int trk, int on, int note, int vel);
void synth_all_off(void);
int  synth_seq_on(int note, int vel);  /* sequencer note (as it sounds): returns an id for synth_seq_off */
int  synth_seq_on_t(int trk, int note, int vel);
void synth_seq_off(int id);
void synth_grain(int ch, int note, int vel, int pan, int atk, int len_ms);   /* FX cloud grain, voices 20..23 */
int  synth_held_notes(int8_t *out, int max);
int  synth_keys_held(void);             /* keys down now */
uint32_t synth_keys_last_ms(void);      /* when a key last went down or up */   /* held keys (octave added), else the last chord */
void synth_tick_1ms(void);             /* glide, vibrato, sweep: from the clock interrupt */
int  synth_active(void);               /* notes sounding */
int  synth_env_now(void);              /* envelope level of the newest note, 0..0x7fff */
int  synth_note_held(int note);        /* for the screen */
