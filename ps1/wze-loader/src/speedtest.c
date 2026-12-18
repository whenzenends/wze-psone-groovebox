/* WZE loader 0.1 (test build)
 *
 * The only program on the memory card. FreePSXBoot starts it; it then:
 *   1. measures how fast it can read from WZE Link 0.4's file area (Pico flash), at three bus
 *      speeds (250 kHz, 500 kHz, 1 MHz) and two ACK timings ('F' normal, 'Q' quick),
 *   2. loads GROOVEBOX.EXE from the file area with the fastest setting that had no errors,
 *      checking every 256-byte block and the CRC32 of the whole file,
 *   3. shows the results for 4 seconds (test build: so they can be photographed),
 *   4. starts WZE Groovebox.
 * If anything fails it stays on screen with the reason, instead of a black screen.
 *
 * Bus protocol (WZE Link 0.4):
 *   host: 81 cmd 00 BH BL 00*256 00 00      cmd 'F' or 'Q', block = BH:BL (256 bytes each)
 *   card: -- flag 5A 5D 00 data*256 chk end  chk = BH^BL^data, end 'G' (or 'N' = no such block)
 */
#include <stdint.h>
#include <string.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxgpu.h>
#include <hwregs_c.h>

#define LOADER_VERSION "0.1-test3"

#define BUF       ((uint8_t *) 0x80100000)   /* program is read here first (up to ~900 KB) */
#define REF       ((uint8_t *) 0x80180000)   /* speed-test reference data (8 KB) */
#define TESTBUF   ((uint8_t *) 0x80182000)
#define STUB_ADDR ((void *) 0x801F0000)
#define TEST_BLOCKS 32                       /* 8 KB per speed test */
#define HOLD_FRAMES 200                      /* results stay on screen ~4 s */

extern const char wze_stub[], wze_stub_end[];

typedef struct { char magic[4]; uint32_t version, count, reserved; } AreaHead;
typedef struct { char name[16]; uint32_t offset, size, crc, flags; } AreaEntry;

/* ---- screen ---------------------------------------------------------------------- */
typedef struct { DISPENV disp; DRAWENV draw; } Buf;
static Buf fb[2];
static int cur;

static int bios_is_pal(void) {
	const char *rom = (const char *) 0xbfc7ff00;
	for (int i = 0; i < 0xc0; i++) {
		if (memcmp(rom + i, "System ROM Version", 18)) continue;
		for (int j = i + 18; j < 0xff && rom[j] >= ' '; j++)
			if (rom[j] == ' ' && (rom[j + 1] == 'E' || rom[j + 1] == 'A' || rom[j + 1] == 'J') &&
			    (rom[j + 2] < ' ')) return rom[j + 1] == 'E';
		return -1;
	}
	return -1;
}

static void screen_init(void) {
	ResetGraph(0);
	int pal = bios_is_pal();
	if (pal >= 0) SetVideoMode(pal ? MODE_PAL : MODE_NTSC);
	for (int i = 0; i < 2; i++) {
		SetDefDispEnv(&fb[i].disp, i ? 0 : 320, 0, 320, 240);
		SetDefDrawEnv(&fb[i].draw, i ? 320 : 0, 0, 320, 240);
		if (GetVideoMode() == MODE_PAL) { fb[i].disp.screen.y = 24; fb[i].disp.screen.h = 240; }
		setRGB0(&fb[i].draw, 0, 0, 0);
		fb[i].draw.isbg = 1;
	}
	FntLoad(960, 0);
	FntOpen(16, 16, 296, 216, 0, 1200);
	SetDispMask(1);
}

static void screen_show(void) {      /* draw what was printed; no wait for the vertical blank */
	DrawSync(0);
	cur ^= 1;
	PutDispEnv(&fb[cur].disp);
	PutDrawEnv(&fb[cur].draw);
	FntFlush(-1);
	DrawSync(0);
}

/* ---- memory-card bus ------------------------------------------------------------- */
static void spin(int n) { for (volatile int i = 0; i < n; i++) ; }

/* One byte out, one byte in. wait_ack: wait for the card's ACK pulse after the byte.
 * Returns the byte received, or a negative error.
 * The byte is read when the ACK arrives (the ACK always follows the byte), not when the
 * "RX not empty" flag says so: in the emulator that flag stays off for the first byte of a
 * transaction (test2, 14 Dec), so the first version waited for it and gave up. The last byte
 * of a transaction has no ACK: there we wait for the flag, or long enough for 8 bits. */
static int ack_seen;
static int sio_byte(uint8_t tx, int wait_ack) {
	int t = 20000;
	while (!(SIO_STAT(0) & 0x0001)) if (!--t) return -1;   /* TX ready */
	SIO_DATA(0) = tx;
	ack_seen = 0;
	if (wait_ack) {
		t = 3000;
		while (!(SIO_STAT(0) & 0x0200)) if (!--t) return -2;   /* ACK seen */
		ack_seen = 1;
		int r = SIO_DATA(0);
		t = 3000;
		while (SIO_STAT(0) & 0x0080) if (!--t) break;          /* ACK released */
		SIO_CTRL(0) = 0x1013;                                  /* keep selected, clear ACK flag */
		IRQ_STAT = (uint16_t) ~(1 << 7);
		return r;
	}
	t = 3000;
	while (!(SIO_STAT(0) & 0x0002)) if (!--t) break;          /* byte in (or ~1 ms passed) */
	return SIO_DATA(0);
}

enum { E_OK = 0, E_NOACK, E_HDR, E_DATA, E_CHK, E_END };
static const char *const ERR_NAME[] = { "OK", "NO ANSWER", "HEADER", "DATA", "CHECKSUM", "END BYTE" };

#ifdef FAKE_LINK   /* emulator test: the file area is built into the loader (src/fake.s) */
extern const uint8_t fake_area[], fake_area_end[];
#endif

/* Read one 256-byte block. Interrupts are off for the whole transaction. */
static int read_block(uint8_t cmd, uint16_t baud, uint16_t blk, uint8_t *dst) {
	int err = E_OK, r;
#ifdef FAKE_LINK
	(void) cmd; (void) r;
	if (fake_area + blk * 256 + 256 > fake_area_end) return E_END;
	memcpy(dst, fake_area + blk * 256, 256);
	spin(baud * 40);          /* pretend: slower setting = longer */
	return err;
#endif
	EnterCriticalSection();
	SIO_BAUD(0) = 0x88;                   /* header always at 250 kHz (test2: 500k/1M failed here) */
	SIO_CTRL(0) = 0x0010;                 /* deselect: WZE Link resets its state */
	spin(150);
	SIO_CTRL(0) = 0x1003;                 /* select port 1, ACK flag on */
	spin(120);
	while (SIO_STAT(0) & 0x0002) (void) SIO_DATA(0);

	if (sio_byte(0x81, 1) < 0) { err = E_NOACK; goto out; }
	if (sio_byte(cmd, 1) < 0) { err = E_NOACK; goto out; }
	if (sio_byte(0x00, 1) != 0x5A) { err = E_HDR; goto out; }
	if (sio_byte(blk >> 8, 1) != 0x5D) { err = E_HDR; goto out; }
	if (sio_byte(blk & 0xFF, 1) < 0) { err = E_HDR; goto out; }
	SIO_BAUD(0) = baud;                   /* data part at the speed being tested */
	uint8_t chk = (blk >> 8) ^ (blk & 0xFF);
	for (int i = 0; i < 256; i++) {
		r = sio_byte(0x00, 1);
		if (r < 0) { err = E_DATA; goto out; }
		dst[i] = r;
		chk ^= r;
	}
	r = sio_byte(0x00, 1);
	if (r != chk) { err = E_CHK; goto out; }
	r = sio_byte(0x00, 0);
	if (r != 'G') err = E_END;
out:
	SIO_CTRL(0) = 0x0000;                 /* deselect */
	IRQ_STAT = (uint16_t) ~(1 << 7);
	ExitCriticalSection();
	spin(60);
	return err;
}

/* Diagnostics for the stop screen: send 81 cmd 00 00 00 00 00 00 and keep what comes back,
 * with a mark for every byte the card ACKed ('+') or didn't ('-'). 'R' is the normal memory
 * card read the BIOS uses (shows whether the bus works at all); 'F' is the WZE file read. */
static uint8_t probe_rx[2][8], probe_ack[2][8];
static int last_err = 0;

static void probe(int k, uint8_t cmd) {
	static const uint8_t tx[8] = { 0x81, 0, 0, 0, 0, 0, 0, 0 };
	EnterCriticalSection();
	SIO_BAUD(0) = 0x88;
	SIO_CTRL(0) = 0x0010; spin(150);
	SIO_CTRL(0) = 0x1003; spin(120);
	while (SIO_STAT(0) & 0x0002) (void) SIO_DATA(0);
	for (int i = 0; i < 8; i++) {
		int r = sio_byte(i == 1 ? cmd : tx[i], 1);
		if (r == -2) r = SIO_DATA(0);          /* no ACK: show the byte anyway */
		probe_rx[k][i] = r < 0 ? 0xEE : r;
		probe_ack[k][i] = ack_seen;
		SIO_CTRL(0) = 0x1013; IRQ_STAT = (uint16_t) ~(1 << 7);
	}
	SIO_CTRL(0) = 0x0000;
	ExitCriticalSection();
	spin(200);
}

static void print_probe(void) {
	for (int k = 0; k < 2; k++) {
		FntPrint(-1, " %c:", k ? 'F' : 'R');
		for (int i = 0; i < 8; i++) FntPrint(-1, " %02X%c", probe_rx[k][i], probe_ack[k][i] ? '+' : '-');
		FntPrint(-1, "\n");
	}
}

/* ---- speeds ---------------------------------------------------------------------- */
static const uint16_t BAUD[3] = { 0x88, 0x44, 0x22 };
static const char *const BAUD_NAME[3] = { "250K", "500K", "  1M" };
#define NCMD 3
static const uint8_t CMD[NCMD] = { 'F', 'Q', 'V' };
static const char *const CMD_NAME[NCMD] = { "NORMAL ", "QUICK  ", "V.QUICK" };

typedef struct { int errors, first_err; uint32_t bps; } Result;
static Result res[NCMD][3];
static int tested;

static uint32_t lines_per_s;   /* horizontal blanks per second: timer 1 counts these */

static uint32_t bytes_per_s(uint32_t bytes, uint32_t lines) {
	if (!lines) return 0;
	/* 32-bit only: 64-bit division hangs on the PS1 (libgcc __divdi3) */
	return (bytes * 125u / lines) * (lines_per_s / 125u) + (bytes * 125u % lines) * (lines_per_s / 125u) / lines;
}

static void print_results(void) {
	if (!tested) return;
	FntPrint(-1, "SPEED TEST (8 KB EACH, DATA SPEED)\n");
	for (int c = 0; c < NCMD; c++)
		for (int b = 0; b < 3; b++) {
			Result *x = &res[c][b];
			if (x->errors) FntPrint(-1, " %s %s ERRORS %d (%s)\n", BAUD_NAME[b], CMD_NAME[c], x->errors, ERR_NAME[x->first_err]);
			else FntPrint(-1, " %s %s %3d.%d KB/S\n", BAUD_NAME[b], CMD_NAME[c], (int) (x->bps / 1024), (int) ((x->bps % 1024) * 10 / 1024));
		}
}

static void speed_test(void) {
	for (int c = 0; c < NCMD; c++)
		for (int b = 0; b < 3; b++) {
			Result *x = &res[c][b];
			uint32_t lines = 0;
			x->errors = 0; x->first_err = 0;
			for (int k = 0; k < TEST_BLOCKS && x->errors < 3; k++) {
				uint16_t t0 = TIMER_VALUE(1);
				int e = read_block(CMD[c], BAUD[b], k, TESTBUF);
				lines += (uint16_t) (TIMER_VALUE(1) - t0);
				if (!e && memcmp(TESTBUF, REF + k * 256, 256)) e = E_DATA;
				if (e) { if (!x->errors) x->first_err = e; x->errors++; }
			}
			x->bps = x->errors ? 0 : bytes_per_s(TEST_BLOCKS * 256, lines);
		}
	tested = 1;
}

/* ---- CRC32 (nibble table) -------------------------------------------------------- */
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

/* ---- main ------------------------------------------------------------------------ */
static void fail_screen(const char *what, const char *hint) {
	probe(0, 'R');
	probe(1, 'F');
	for (;;) {
		FntPrint(-1, "WZE LOADER " LOADER_VERSION "\n\n");
		FntPrint(-1, "STOPPED: %s\n\n%s\n\n", what, hint);
		FntPrint(-1, "LAST ERROR: %s\nBUS CHECK (PLEASE PHOTOGRAPH):\n", ERR_NAME[last_err]);
		print_probe();
		FntPrint(-1, "\n");
		print_results();
		screen_show();
		VSync(0);
	}
}

int main(void) {
	screen_init();
	lines_per_s = GetVideoMode() == MODE_PAL ? 15625 : 15734;
	TIMER_CTRL(1) = 0x0100;           /* timer 1 counts horizontal blanks, free running */

	SIO_CTRL(0) = 0x0040;             /* reset the port */
	SIO_MODE(0) = 0x000D;             /* x1, 8 bits, no parity */
	SIO_BAUD(0) = 0x0088;
	SIO_CTRL(0) = 0x0000;

	FntPrint(-1, "WZE LOADER " LOADER_VERSION "\n\nTALKING TO WZE LINK...\n");
	screen_show();

	/* reference read at the safest setting */
	for (int k = 0; k < TEST_BLOCKS; k++) {
		int e = E_OK;
		for (int tries = 0; tries < 4; tries++) if (!(e = read_block('F', 0x88, k, REF + k * 256))) break;
		last_err = e;
		if (e) fail_screen("NO VALID REPLY FROM WZE LINK",
			"IS WZE LINK 0.4-TEST2 (FILE 31) ON THE ZERO?\n(GO BACK: FIRMWARE 0.3 + CARD 28)");
	}
	const AreaHead *h = (const AreaHead *) REF;
	if (memcmp(h->magic, "WZEF", 4)) fail_screen("NO FILES ON WZE LINK", "FLASH THE FILE BUNDLE UF2.");

	speed_test();

	/* fastest setting without errors */
	int bc = 0, bb = 0; uint32_t best = 0;
	for (int c = 0; c < NCMD; c++)
		for (int b = 0; b < 3; b++)
			if (!res[c][b].errors && res[c][b].bps > best) { best = res[c][b].bps; bc = c; bb = b; }

	/* find the program */
	const AreaEntry *ent = 0;
	const AreaEntry *list = (const AreaEntry *) (REF + sizeof(AreaHead));
	for (uint32_t i = 0; i < h->count && i < 7; i++)
		if (!strcmp(list[i].name, "GROOVEBOX.EXE")) ent = &list[i];
	if (!ent) fail_screen("GROOVEBOX.EXE NOT FOUND", "FLASH THE FILE BUNDLE UF2.");
	uint32_t size = ent->size, want = ent->crc, first = ent->offset / 256;
	uint32_t nblk = (size + 255) / 256;

	/* load */
	uint32_t lines = 0, retries = 0;
	for (uint32_t k = 0; k < nblk; k++) {
		int e = E_OK;
		for (int tries = 0; tries < 6; tries++) {
			int c = tries < 3 ? bc : 0, b = tries < 3 ? bb : 0;   /* last tries: safest setting */
			uint16_t t0 = TIMER_VALUE(1);
			e = read_block(CMD[c], BAUD[b], first + k, BUF + k * 256);
			lines += (uint16_t) (TIMER_VALUE(1) - t0);
			if (!e) break;
			retries++;
		}
		last_err = e;
		if (e) fail_screen("A BLOCK KEEPS FAILING", "CHECK THE WIRES, THEN TRY AGAIN.");
		if ((k & 31) == 31) {
			FntPrint(-1, "WZE LOADER " LOADER_VERSION "\n\nLOADING GROOVEBOX  %d / %d KB\n", (int) (k * 256 / 1024), (int) (size / 1024));
			screen_show();
		}
	}
	uint32_t got = crc32(BUF, size);
	uint32_t load_bps = bytes_per_s(size, lines);
	uint32_t load_ms = lines * 1000 / lines_per_s;

	const char *exe = (const char *) BUF;
	uint32_t pc = *(uint32_t *) (BUF + 0x10), t_addr = *(uint32_t *) (BUF + 0x18), t_size = *(uint32_t *) (BUF + 0x1C);
	int exe_ok = !memcmp(exe, "PS-X EXE", 8) && t_addr >= 0x80010000 && t_addr + t_size < 0x80100000 &&
	             t_size + 0x800 <= size;

	for (int f = 0; f < HOLD_FRAMES; f++) {
		FntPrint(-1, "WZE LOADER " LOADER_VERSION "\n\n");
		print_results();
		FntPrint(-1, "\nBEST: %s %s\n", BAUD_NAME[bb], CMD_NAME[bc]);
		FntPrint(-1, "LOADED %d KB IN %d MS (%d KB/S)\nRETRIES %d  CRC %s\n", (int) (size / 1024), (int) load_ms,
		         (int) (load_bps / 1024), (int) retries, got == want ? "OK" : "WRONG");
		if (got != want || !exe_ok) break;
		FntPrint(-1, "\nSTARTING IN %d...\n", (HOLD_FRAMES - f) / 50 + 1);
		screen_show();
		VSync(0);
		/* keep the bus busy: after 3 s of silence WZE Link thinks the console was switched
		   off and starts the hands-free button presses again */
		if (!(f & 7)) read_block(CMD[bc], BAUD[bb], 0, TESTBUF);
	}
	if (got != want) fail_screen("CRC WRONG", "THE PROGRAM DID NOT ARRIVE INTACT.");
	if (!exe_ok) fail_screen("NOT A PS1 PROGRAM", "FLASH THE FILE BUNDLE UF2 AGAIN.");

	/* start it: copy the stub out of the way, then copy the program over the loader */
	DrawSync(0);
	StopCallback();
	memcpy(STUB_ADDR, wze_stub, wze_stub_end - wze_stub);
	FlushCache();
	((void (*)(void *, const void *, uint32_t, uint32_t)) STUB_ADDR)
		((void *) t_addr, BUF + 0x800, (t_size + 3) & ~3u, pc);
	return 0;
}
