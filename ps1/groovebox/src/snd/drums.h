/* WZE Groovebox 1.0 drums: the WZE-50 Studio's 8 drums and 12 KITs. Each drum is rendered
 * (drumgen.c) into sound RAM when its kit or its settings change, then played on its own SPU
 * voice (12..19). */
#pragma once
#include <stdint.h>
#include "snd/drumkits.h"

#define NDRUM 8
extern const char *const drum_names[NDRUM];
extern const char *const drum_short[NDRUM];

typedef struct {
	uint8_t kit, engine;               /* KIT loaded, 0 analog / 1 chip */
	int8_t  oct[NDRUM];
	uint8_t tune[NDRUM], decay[NDRUM], tone[NDRUM], lvl[NDRUM];   /* 0..100 */
	uint8_t level;                     /* the drum track's volume 0..100 */
	uint8_t send;                      /* drums into the reverb */
} DrumSet;
extern DrumSet drum;
extern volatile uint32_t drum_flash;   /* bit per drum: just played (the screen clears it) */

void drums_init(void);                 /* kit 1 (drums_service renders it over the first frames) */
void drums_load_kit(int k);            /* settings of a kit; drums_service() renders them */
void drums_changed(int d);             /* a drum's settings changed (-1 = all) */
int  drums_service(void);              /* main loop: render one changed drum; 1 = did some work */
int  drums_busy(void);
void drum_trigger(int d, int vel);     /* vel 0..100 */
void drums_all_off(void);
