/* Modified by WhenZenEnds for WZE Link (2026), from PicoMemcard v1.0.0 by dangiu. GPL v3. Changes: see WZE-LINK.md. */
#ifndef __CONFIG_H__
#define __CONFIG_H__

/* Global configuration options for PicoMemcard */
#define TUD_MOUNT_TIMEOUT	3000			// max time (in ms) before giving up on MSC mode (USB) and starting memcard simulation
#define MSC_WRITE_SYNC_TIMEOUT 1 * 1000		// time (in ms) expired since last MSC write before exporting RAM disk into LFS
#define IDLE_AUTOSYNC_TIMEOUT 5 * 1000		// time (in ms) the memory card must be inactive before automatic sync from RAM to LFS
#define MEMCARD_FILE_NAME	"memcard.mcr"	// name of memory card file image

/* WZE Link: hands-free boot. During boot the Pico also answers as controller 1 and
 * presses UP then X (Memory Card in the BIOS menu) until the card's directory is read
 * (FreePSXBoot fires then), then stops answering as a controller for good.
 * It re-arms when the console has been quiet for HF_REARM_MS (switched off). */
#define WZE_LINK_VERSION   "0.5.2"
#define HF_ENABLED         1
#define HF_START_POLLS     120      // pad polls (~50-60 per second) before the first press
#define HF_CYCLE_POLLS     36       // one UP tap + one X tap per cycle
#define HF_GIVE_UP_POLLS   3600     // stop after ~1 minute if the card is never read
#define HF_REARM_MS        3000     // console quiet this long = switched off: arm again

/* WZE Link 0.2: serial MIDI in. After the hands-free boot the Pico keeps answering the PS1's
 * controller-1 polls, as a NeGcon-type device (ID 0x23, 6 data bytes), and puts up to 2 MIDI
 * events (status, data1, data2) in each reply. Wire a MIDI source's TX (3.3 V logic) to GP1.
 * 0.3: also a USB MIDI host on the USB-C socket (needs 5 V fed to the 5V pin, see WZE-LINK.md). */
#define MIDI_ENABLED       1
#define MIDI_RX_PIN        1        // UART0 RX
#define MIDI_BAUD          31250
#define MIDI_PAD_ID        0x23     // 3 halfwords = 6 data bytes

/* Board targeted by build */
//#define PICO
#define RP2040ZERO


/* PSX Interface Pinout */
#ifdef PICO
	#define PIN_DAT 5
	#define PIN_CMD PIN_DAT + 1		// must be immediately after PIN_DAT
	#define PIN_SEL PIN_CMD + 1		// must be immediately after PIN_CMD
	#define PIN_CLK PIN_SEL + 1		// must be immediately after PIN_SEL
	#define PIN_ACK 9
#endif

#ifdef RP2040ZERO
	#define PIN_DAT 9
	#define PIN_CMD PIN_DAT + 1		// must be immediately after PIN_DAT
	#define PIN_SEL PIN_CMD + 1		// must be immediately after PIN_CMD
	#define PIN_CLK PIN_SEL + 1		// must be immediately after PIN_SEL
	#define PIN_ACK 13
#endif

#endif