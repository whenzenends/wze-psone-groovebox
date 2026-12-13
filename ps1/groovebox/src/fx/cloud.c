/* WZE Groovebox 1.0 FX cloud (see cloud.h). From the WZE Lab's Reverb Station: grains of the
 * current sound, on the notes you hold (or the last chord), played into the PS1's reverb. */
#include <stdint.h>
#include <string.h>

#include "fx/cloud.h"
#include "snd/synth.h"
#include "sys/clock.h"

const char *const cloud_mode_names[CM_COUNT] = { "OFF", "MOSAIC", "HAZE", "TUNNEL", "STRUM", "BLOCKS" };
const char *const cloud_mode_help[CM_COUNT] = {
	"NO CLOUD: JUST THE REVERB", "RANDOM GRAINS, OCTAVES APART", "SLOW OVERLAPPING SWELLS",
	"LONG DRONES UNDER THE NOTES", "RISING ARPEGGIO GRAINS", "STUTTERED RHYTHMIC BLOCKS" };

Cloud cloud = { .mode = CM_OFF, .act = 50, .time = 50, .shape = 40, .pitch = 2, .spread = 60, .level = 70 };
CloudPart cloud_part[CLOUD_NPART];
int cloud_freeze = 0;

static int part_i = 0, voice_rr = 0, strum_i = 0, block_left = 0, block_note = 0;
static uint32_t next_ms = 0;
static uint32_t rng = 0x2545f491;
static int rnd(int n) { rng = rng * 1103515245u + 12345u; return (int) ((rng >> 16) % (uint32_t) (n > 0 ? n : 1)); }

void cloud_particle(int ang, int size, uint32_t col) {
	CloudPart *p = &cloud_part[part_i];
	part_i = (part_i + 1) % CLOUD_NPART;
	p->ang = (int16_t) (ang & 255); p->life = 64; p->size = (int16_t) size; p->col = col;
}

static void grain(int note, int len_ms, int atk, int vel) {
	int pan = cloud.spread ? rnd(cloud.spread * 16 / 100 + 1) - cloud.spread * 8 / 100 : 0;
	if (pan < -8) pan = -8;
	if (pan > 8) pan = 8;
	synth_grain(20 + voice_rr, note, vel * cloud.level / 100, pan, atk, len_ms);
	voice_rr = (voice_rr + 1) & 3;
	cloud_particle(note * 21 + rnd(40), 4 + len_ms / 60, (note % 12 == 0) ? 0xffffff : (note & 1) ? 0xd070b0 : 0x6090e0);
}

/* a note from the held chord, spread over PITCH octaves */
static int pick(void) {
	int8_t n[8];
	int c = synth_held_notes(n, 8);
	int oct = rnd(cloud.pitch + 1);
	return n[rnd(c)] + 12 * oct - (cloud.pitch ? 12 : 0);
}

void cloud_burst(void) { for (int i = 0; i < 4; i++) grain(pick(), 80 + cloud.shape * 4, 0, 100); }

void cloud_dice(void) {
	cloud.act = 20 + rnd(81); cloud.time = rnd(101); cloud.shape = rnd(101);
	cloud.pitch = rnd(4); cloud.spread = 30 + rnd(71);
}

void cloud_update(void) {
	uint32_t now = sys_ms;
	if (cloud.mode == CM_OFF || cloud_freeze) return;
	if ((int32_t) (now - next_ms) < 0) return;
	/* like a pedal: the cloud follows what you play. Grains while keys are held, and for a
	 * moment after (longer with a long SHAPE); TUNNEL drones only while held. */
	if (!synth_keys_held() && (cloud.mode == CM_TUNNEL || now - synth_keys_last_ms() > 800u + (uint32_t) cloud.shape * 25u)) return;
	int t = cloud.time, act = cloud.act, sh = cloud.shape;
	int gap = 420 - t * 39 / 10;                                   /* 420 ms .. 30 ms */
	switch (cloud.mode) {
	case CM_MOSAIC:
		for (int n = 1 + act / 34; n > 0; n--)
			if (rnd(100) < 30 + act * 7 / 10) grain(pick(), 40 + sh * 5, sh / 10, 85);
		next_ms = now + gap;
		break;
	case CM_HAZE:
		if (rnd(100) < 40 + act / 2) grain(pick() - 12 * (rnd(3) == 0), 300 + sh * 20, 30 + sh / 2, 80);
		next_ms = now + gap * 2 / 3 + 20;
		break;
	case CM_TUNNEL: {
		int8_t n[8];
		int c = synth_held_notes(n, 8);
		grain(n[rnd(c)] - 12, 1500 + sh * 25, 50 + sh / 3, 80);
		if (act > 40) grain(n[rnd(c)], 1200 + sh * 20, 55, 60);
		next_ms = now + 600 + (100 - t) * 30;
		break; }
	case CM_STRUM: {
		int8_t n[8];
		int c = synth_held_notes(n, 8);
		int span = 4 + cloud.pitch * 4;
		int i = strum_i++ % span;
		grain(n[i % c] + 12 * (i / c) - 12, 60 + sh * 4, sh / 12, 90 - (i * 40) / span);
		next_ms = now + gap / 2 + 15 + (i == span - 1 ? 300 : 0);
		break; }
	case CM_BLOCKS:
		if (block_left <= 0) { block_note = pick(); block_left = 2 + rnd(2 + act / 20); }
		block_left--;
		grain(block_note, 30 + sh * 2, 0, 95);
		next_ms = now + (gap / 3 + 25) * (rnd(4) == 0 ? 2 : 1);
		break;
	}
}

void cloud_age(void) {
	if (cloud_freeze) return;
	for (int i = 0; i < CLOUD_NPART; i++) if (cloud_part[i].life > 0) cloud_part[i].life -= 2;
}
