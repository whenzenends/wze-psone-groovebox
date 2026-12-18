/* WZE loader 0.2
 *
 * The only program on the memory card (FreePSXBoot starts it). It plays the WhenZenEnds intro
 * and, between the intro's frames, reads WZE Groovebox from WZE Link's file area (Pico flash)
 * over the memory-card bus. When the intro ends it checks the program (CRC32) and starts it;
 * the Groovebox then skips its own intro (boot flag in the scratchpad, 0x1F8003F0).
 *
 * Bus speed (measured on the PSone, 14 Dec): data at 500 kHz with WZE Link's very quick ACK,
 * 38.7 KB/s. If a block fails it steps down: 500K quick, 250K quick, 250K normal.
 * The intro is the Groovebox's own code (intro, score, sound chip, drawing), built in here
 * from ../groovebox/src, so there's one intro, not two.
 * If anything fails it stops on a text screen with the reason and a bus check.
 */
#include <stdint.h>
#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxgpu.h>
#include <hwregs_c.h>

#include "bus.h"
#include "ui/ui.h"
#include "snd/spu.h"
#include "sys/clock.h"
#include "sys/wze_hw.h"
#include "data/intro.h"

#define LOADER_VERSION "0.2"

#define BUF        ((uint8_t *) 0x80100000)       /* the program is read here first */
#define HEAD       ((uint8_t *) 0x801E0000)       /* file area block 0 (file list) */
#define STUB_ADDR  ((void *) 0x801F0000)
#define BOOT_FLAG  ((volatile uint32_t *) 0x1F8003F0)       /* scratchpad: used by neither program */
#define BOOT_MAGIC 0x49455A57u                    /* "WZEI": the intro has already played */
#define LOAD_MS_PER_FRAME 14                      /* bus time per intro frame: the intro is time-based,
                                                      it just draws fewer frames */

extern const char wze_stub[], wze_stub_end[];

typedef struct { char magic[4]; uint32_t version, count, reserved; } AreaHead;
typedef struct { char name[16]; uint32_t offset, size, crc, flags; } AreaEntry;

/* clock.c calls the synth's 1 ms job; the loader has no synth */
void synth_tick_1ms(void) {}

/* ---- bus speeds, fastest first ------------------------------------------------------ */
static const struct { uint8_t cmd; uint16_t baud; } SPEED[4] = {
	{ 'V', BAUD_500K }, { 'Q', BAUD_500K }, { 'Q', BAUD_250K }, { 'F', BAUD_250K } };
static int speed;           /* index into SPEED */
static int load_err;        /* BUS_... error that stopped loading, 0 = fine */
static uint32_t first, nblk, next_blk, retries;

/* Load up to n blocks. Returns 1 when the whole program is in. */
static int load_some(int n) {
	while (n-- > 0 && next_blk < nblk && !load_err) {
		int e, tries = 0;
		while ((e = bus_read_block(SPEED[speed].cmd, SPEED[speed].baud, first + next_blk, BUF + next_blk * 256))) {
			retries++;
			if (++tries < 3) continue;
			if (speed == 3) { load_err = e; return 0; }
			speed++; tries = 0;                   /* step down to a safer speed */
		}
		next_blk++;
	}
	return next_blk >= nblk;
}

static int intro_hook(void) {   /* called once per intro frame (as "any button?") */
	uint32_t t0 = sys_ms;
	while (sys_ms - t0 < LOAD_MS_PER_FRAME && !load_err && !load_some(1)) ;
	return 0;                   /* never skip: the intro is the loading time */
}

/* ---- CRC32 (nibble table) ----------------------------------------------------------- */
static uint32_t crc32(const uint8_t *p, uint32_t n) {
	static const uint32_t T[16] = {
		0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
		0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C };
	uint32_t c = 0xFFFFFFFF;
	while (n--) {
		c ^= *p++;
		c = (c >> 4) ^ T[c & 15];
		c = (c >> 4) ^ T[c & 15];
	}
	return ~c;
}

/* ---- stop screen -------------------------------------------------------------------- */
static void fail_screen(const char *what, const char *hint) {
	static DISPENV d; static DRAWENV e;
	spu_master(0);
	ResetGraph(0);
	SetDefDispEnv(&d, 0, 0, 320, 240);
	SetDefDrawEnv(&e, 0, 0, 320, 240);
	if (GetVideoMode() == MODE_PAL) d.screen.y = 24;
	setRGB0(&e, 0, 0, 40);
	e.isbg = 1;
	PutDispEnv(&d);
	SetDispMask(1);
	FntLoad(960, 0);
	FntOpen(16, 16, 296, 216, 0, 1200);
	for (;;) {
		PutDrawEnv(&e);
		FntPrint(-1, "WZE LOADER " LOADER_VERSION "\n\nSTOPPED: %s\n\n%s\n\n", what, hint);
		FntPrint(-1, "LAST ERROR: %s  SPEED %d  BLOCK %d/%d\n", BUS_ERR_NAME[load_err], speed, (int) next_blk, (int) nblk);
		FntPrint(-1, "BUS CHECK (PLEASE PHOTOGRAPH):\n");
		bus_probe_print();
		FntPrint(-1, "\nTO GO BACK: FIRMWARE 0.3 + CARD 28");
		FntFlush(-1);
		DrawSync(0);
		VSync(0);
	}
}

/* ---- main --------------------------------------------------------------------------- */
int main(void) {
	ui_init();
	spu_init();
	clock_init();
	wze_hw_init();
	spu_master(90);
	/* No StopPAD()/StopCARD(): in the emulator they made the intro draw at a third of its speed.
	   Instead bus.c holds back only the vertical-blank interrupt (where the BIOS polls pads)
	   during each block, so the sound timer keeps running. */
	bus_init();

	/* the file list, at the safest speed */
	int e = BUS_OK;
	for (int tries = 0; tries < 4; tries++) if (!(e = bus_read_block('F', BAUD_250K, 0, HEAD))) break;
	load_err = e;
	if (e) fail_screen("NO VALID REPLY FROM WZE LINK", "IS WZE LINK 0.4 ON THE ZERO?\nARE ALL THE WIRES FIRM?");
	const AreaHead *h = (const AreaHead *) HEAD;
	if (memcmp(h->magic, "WZEF", 4)) fail_screen("NO FILES ON WZE LINK", "FLASH THE CARD + FILES UF2 AGAIN.");
	const AreaEntry *ent = 0, *list = (const AreaEntry *) (HEAD + sizeof(AreaHead));
	for (uint32_t i = 0; i < h->count && i < 7; i++)
		if (!strcmp(list[i].name, "GROOVEBOX.EXE")) ent = &list[i];
	if (!ent) fail_screen("GROOVEBOX.EXE NOT FOUND", "FLASH THE CARD + FILES UF2 AGAIN.");
	uint32_t size = ent->size, want = ent->crc;
	first = ent->offset / 256;
	nblk = (size + 255) / 256;

	/* the intro, loading in the background; then whatever is left */
	intro_run(intro_hook);
	while (!load_err && !load_some(8)) ;
	if (load_err) fail_screen("A BLOCK KEEPS FAILING", "CHECK THE WIRES, THEN TRY AGAIN.");

	if (crc32(BUF, size) != want) fail_screen("CRC WRONG", "THE PROGRAM DID NOT ARRIVE INTACT.");
	uint32_t pc = *(uint32_t *) (BUF + 0x10), t_addr = *(uint32_t *) (BUF + 0x18), t_size = *(uint32_t *) (BUF + 0x1C);
	if (memcmp(BUF, "PS-X EXE", 8) || t_addr < 0x80010000 || t_addr + t_size >= 0x80100000 || t_size + 0x800 > size)
		fail_screen("NOT A PS1 PROGRAM", "FLASH THE CARD + FILES UF2 AGAIN.");

	/* start it: tell it the intro has played, copy the stub out of the way, copy + jump */
	*BOOT_FLAG = BOOT_MAGIC;
	spu_master(0);
	DrawSync(0);
	StopCallback();
	memcpy(STUB_ADDR, wze_stub, wze_stub_end - wze_stub);
	FlushCache();
	((void (*)(void *, const void *, uint32_t, uint32_t)) STUB_ADDR)
		((void *) t_addr, BUF + 0x800, (t_size + 3) & ~3u, pc);
	return 0;
}
