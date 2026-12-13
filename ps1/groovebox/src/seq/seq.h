/* WZE Groovebox 1.0 sequencer: the WZE-50 Studio's two tracks on one clock.
 *   SEQ  : up to 32 steps x 3 notes with lengths, played with the current sound, + TRANSPOSE,
 *          snapped to a SCALE on ROOT (which can DRIFT), in one of 10 step orders (MODE).
 *   DRUM : 8 drums x up to 32 steps (off / hit / accent), own MODE, CHANCE, RANDOM patterns.
 * Runs on the 1 ms clock interrupt; the screen and the keys call the functions below. */
#pragma once
#include <stdint.h>
#include "snd/drums.h"

#define SEQ_STEPS 32
#define SEQ_POLY  3
#define BASE_NOTE 53                   /* key 1 = F3 */

enum { SM_FORWARD, SM_BACKWARD, SM_PINGPONG, SM_RANDOM, SM_DRUNK, SM_SHUFFLE, SM_STRIDE, SM_CONVERGE, SM_STUTTER, SM_ROTATE, SM_COUNT };
enum { DR_OFF, DR_FIFTH, DR_FOURTH, DR_UP, DR_DOWN, DR_RANDOM, DR_COUNT };
#define NSCALE 13
extern const char *const seq_mode_names[SM_COUNT];
extern const char *const seq_mode_amt[SM_COUNT];
extern const char *const scale_names[NSCALE];
extern const uint16_t scale_mask[NSCALE];
extern const char *const root_names[12];
extern const char *const drift_names[DR_COUNT];
extern const char *const every_names[4];

typedef struct {
	int bpm, swing;                    /* 50..220, 0..70 */
	int synth_len, transpose, mute_s;
	int seq_mode, seq_amt;
	int root, scale, drift, every;     /* every: 0..3 = 1 2 4 8 loops */
	int drum_mode, drum_amt, drum_chance;
	int drum_len, mute_d, rnd, metronome;
} SeqParams;
extern SeqParams sp;
extern int8_t  sq[SEQ_STEPS][SEQ_POLY];        /* note, -1 = empty */
extern uint8_t sq_len[SEQ_STEPS][SEQ_POLY];
extern uint8_t dpat[NDRUM][SEQ_STEPS];         /* 0 off, 1 hit, 2 accent */

extern volatile uint8_t seq_run, drum_run, playing, rec_on, drec_on;
extern volatile int     synth_step, drum_step, root_drift;
extern volatile uint8_t entry_held;
extern int     seq_cursor, seq_sect, drum_sel, entry_len;
extern uint8_t drum_keys_steps, loop_page;

/* LOOPER: everything played while REC is on, kept as played and looped over 1..8 bars */
#define LOOP_MAX 768
typedef struct { uint16_t pos; uint8_t note, flags; } LoopEv;   /* flags: 0x80 = note on, low 7 bits = pass */
extern LoopEv loop_ev[LOOP_MAX];
extern int    loop_n, loop_bars, loop_mute;
extern volatile uint8_t loop_run, loop_rec;
extern volatile int     loop_pos;
int  seq_loop_len(void);               /* in 1/32 steps */
void loop_play_toggle(void);
void loop_rec_toggle(void);
void loop_clear(void);
int  loop_undo(void);

void seq_init(void);
void seq_key(int key, int on, int vel);        /* a plain key 0..31 */
void seq_play_toggle(void);
void drum_play_toggle(void);
void seq_stop_all(void);
void seq_panic(void);
void seq_clear(void);
void drum_clear(void);
void seq_clear_step(int step);
int  seq_count(void);
void seq_entry_len(int len);
void drum_random_new(void);
void drum_random_apply(void);
int  seq_preview(int mode, int amt, int len, int8_t *out, int n);
int  seq_play_root(void);
int  seq_white_index(int key);
