/* Lean SPU layer for WZE Groovebox 1.0: voice registers, key on/off (batched), gates,
 * reverb (presets, levels, push/freeze), master volume. No stored samples: the waves
 * come from wavegen.c, the drums (stage 2) are rendered at start-up. */
#pragma once
#include <stdint.h>

#define SPU_WAVE_BASE 0x58000                 /* generated waves; drums go below (stage 2) */

void spu_init(void);

/* Start a voice. addr = sound RAM address, pitch = pitch register, vol 0..0x3fff,
 * a1/a2 = ADSR registers, rev = reverb send, noise = use the noise generator. */
void spu_voice(int ch, uint32_t addr, uint16_t pitch, int vol_l, int vol_r,
               uint16_t a1, uint16_t a2, int rev, int noise);
void spu_key_on(uint32_t mask);               /* batched inside spu_batch(1)..spu_batch(0) */
void spu_key_off(uint32_t mask);
void spu_batch(int on);                       /* 1: collect key-ons, 0: send them in one write */
void spu_gate(int ch, int ms);                /* key-off after ms (0 = none) */
void spu_pmod(int ch, int on);                /* pitch modulation of ch by ch-1 (FM) */
void spu_tick_1ms(void);                      /* gates, from the clock interrupt */
int  spu_level(int ch);                       /* envelope level now (0 = silent) */
void spu_noise_rate(int rate);                /* 0..63, shared by all noise voices */

void spu_reverb_preset(int idx);              /* 0 = off */
void spu_reverb_levels(int wet, int in);      /* 0..100 */
void spu_reverb_push(int push, int freeze);
const char *spu_reverb_name(int idx);
int  spu_reverb_count(void);
void spu_master(int vol);                     /* 0..100 */
void spu_panic(void);
