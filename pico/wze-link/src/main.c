/* Modified by WhenZenEnds for WZE Link (2026), from PicoMemcard v1.0.0 by dangiu. GPL v3. Changes: see WZE-LINK.md. */
/* WZE Link 0.3 (PicoMemcard v1.0.0 based): memory card 1 + hands-free boot + MIDI in.
 * 0.3: no USB drive mode any more (cards are flashed as UF2 files with BOOT, which still works).
 * The USB-C socket is a USB MIDI host from power-up; serial MIDI on GP1 keeps working too. */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/time.h"
#include "lfs.h"
#include "lfs_disk.h"
#include "memcard_simulator.h"
#include "led.h"
#include "config.h"

/* TinyUSB's clock when there is no board support package */
uint32_t tusb_time_millis_api(void) { return to_ms_since_boot(get_absolute_time()); }

int main(void) {
	stdio_init_all();
	led_init();

	lfs_t lfs;
	int lfs_status = lfs_mount(&lfs, &LFS_CFG);	// mount the card storage
	if (lfs_status) {
		lfs_format(&lfs, &LFS_CFG);			// first boot: format
		lfs_mount(&lfs, &LFS_CFG);
	}
	lfs_unmount(&lfs);

	simulate_memory_card();					// core 1: PS1 bus; core 0: interrupts, USB host, LED
	return 0;
}
