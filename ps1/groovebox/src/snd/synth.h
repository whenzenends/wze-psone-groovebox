/* WZE Groovebox 1.0 synth: the WZE-50 Studio's sound (WAVES / 8-BIT / FM engines, ten
 * presets, ADSR, mono + glide, hold, octave) rebuilt on the PS1 sound chip.
 * 6 notes at once; each note uses a pair of SPU voices (main + partner for detune or FM). */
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

#define NUM_PRESETS 10
#define NUM_USER    13
extern const PresetDef synth_presets[NUM_PRESETS];
extern const uint8_t   user_keys[NUM_USER];        /* black keys = user slots U1..U13 */
extern const char *const eng_names[NUM_ENG];
extern const uint8_t   eng_nvar[NUM_ENG];
extern const char *const var_names[NUM_ENG][5];
extern const char *const shape_names[NUM_ENG][4];
extern const uint8_t   shape_ok[NUM_ENG][4];       /* 0 = the PS1 has nothing for it (no filter etc.) */

extern Patch   synth_patch;            /* the sound being played */
extern int8_t  synth_octave;           /* -2..+2 */
extern uint8_t synth_hold;
extern uint8_t synth_level;            /* 0..100 (SETTINGS > VOLUME > SYNTH) */
extern int     synth_preset_idx;       /* last preset loaded (-1 = user / edited) */
extern uint8_t synth_changed;          /* the '*' after the name */

void synth_init(void);
void synth_load_preset(int i);
void synth_settings_changed(void);    /* after editing mono / glide */
void synth_user_save(int slot);
int  synth_user_load(int slot);        /* 0 = slot empty */
int  synth_user_used(int slot);
void synth_note(int on, int note, int vel);   /* live notes (MIDI note number, octave added here) */
void synth_all_off(void);
int  synth_seq_on(int note, int vel);  /* sequencer note (as it sounds): returns an id for synth_seq_off */
void synth_seq_off(int id);
void synth_grain(int ch, int note, int vel, int pan, int atk, int len_ms);   /* FX cloud grain, voices 20..23 */
int  synth_held_notes(int8_t *out, int max);
int  synth_keys_held(void);             /* keys down now */
uint32_t synth_keys_last_ms(void);      /* when a key last went down or up */   /* held keys (octave added), else the last chord */
void synth_tick_1ms(void);             /* glide, vibrato, sweep: from the clock interrupt */
int  synth_active(void);               /* notes sounding */
int  synth_env_now(void);              /* envelope level of the newest note, 0..0x7fff */
int  synth_note_held(int note);        /* for the screen */
