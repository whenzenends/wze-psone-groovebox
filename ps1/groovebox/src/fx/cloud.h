/* WZE Groovebox 1.0 FX cloud: grains of the current sound played into the PS1 reverb, in the spirit
 * of a Hologram Microcosm. The PSone has no audio input, so the grains are re-played notes: the
 * keys you hold (or the last chord) in one of 5 MODEs, while you play and for a moment after.
 * Grains use SPU voices 20..23. Starts OFF. */
#pragma once
#include <stdint.h>

enum { CM_OFF, CM_MOSAIC, CM_HAZE, CM_TUNNEL, CM_STRUM, CM_BLOCKS, CM_COUNT };
extern const char *const cloud_mode_names[CM_COUNT];
extern const char *const cloud_mode_help[CM_COUNT];

typedef struct { int mode, act, time, shape, pitch, spread, level; } Cloud;   /* pitch 0..3 octaves */
extern Cloud cloud;
extern int cloud_freeze;                /* no new grains (the reverb holds) */

#define CLOUD_NPART 40
typedef struct { int16_t ang, life, size; uint32_t col; } CloudPart;
extern CloudPart cloud_part[CLOUD_NPART];

void cloud_update(void);                /* main loop: plays grains when due */
void cloud_age(void);                   /* main loop: particles fade */
void cloud_burst(void);                 /* 4 grains now */
void cloud_dice(void);                  /* random ACTIVITY, TIME, SHAPE, PITCH, SPREAD */
void cloud_particle(int ang, int size, uint32_t col);   /* a dot in the hologram (notes, drums) */
