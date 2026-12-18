/* WZE loader: reading WZE Link 0.4's file area over the memory-card bus (see bus.h).
 * Same bus code as the speed tests (speedtest.c, 14 Dec), which loaded the Groovebox on the
 * PSone: header at 250 kHz, then the 256 data bytes at the chosen speed. */
#include <stdint.h>
#include <psxapi.h>
#include <psxgpu.h>
#include <hwregs_c.h>

#include "bus.h"

const char *const BUS_ERR_NAME[] = { "OK", "NO ANSWER", "HEADER", "DATA", "CHECKSUM", "END BYTE" };

static void spin(int n) { for (volatile int i = 0; i < n; i++) ; }

void bus_init(void) {
	SIO_CTRL(0) = 0x0040;             /* reset the port */
	SIO_MODE(0) = 0x000D;             /* x1, 8 bits, no parity */
	SIO_BAUD(0) = 0x0088;
	SIO_CTRL(0) = 0x0000;
	IRQ_MASK &= (uint16_t) ~(1 << 7);  /* no interrupt per ACK: the loader polls */
}

/* One byte out, one byte in. The byte is read when the ACK arrives (the "RX not empty" flag
 * is unreliable for the first byte). The last byte of a transaction has no ACK. */
static int ack_seen;
static int sio_byte(uint8_t tx, int wait_ack) {
	int t = 20000;
	while (!(SIO_STAT(0) & 0x0001)) if (!--t) return -1;
	SIO_DATA(0) = tx;
	ack_seen = 0;
	if (wait_ack) {
		t = 3000;
		while (!(SIO_STAT(0) & 0x0200)) if (!--t) return -2;
		ack_seen = 1;
		int r = SIO_DATA(0);
		t = 3000;
		while (SIO_STAT(0) & 0x0080) if (!--t) break;
		SIO_CTRL(0) = 0x1013;
		IRQ_STAT = (uint16_t) ~(1 << 7);
		return r;
	}
	t = 3000;
	while (!(SIO_STAT(0) & 0x0002)) if (!--t) break;
	return SIO_DATA(0);
}

#ifdef FAKE_LINK   /* emulator test: the file area is built into the loader */
#include <string.h>
extern const uint8_t fake_area[], fake_area_end[];
#endif

int bus_read_block(uint8_t cmd, uint16_t baud, uint16_t blk, uint8_t *dst) {
	int err = BUS_OK, r;
#ifdef FAKE_LINK
	(void) cmd; (void) r;
	if (fake_area + blk * 256 + 256 > fake_area_end) return BUS_END;
	memcpy(dst, fake_area + blk * 256, 256);
	spin(baud == BAUD_500K ? 5500 : 11000);   /* about as long as the real bus (6.6 ms at 500K) */
	return err;
#endif
	uint16_t mask = IRQ_MASK;
	IRQ_MASK = mask & (uint16_t) ~(1 << 0);   /* no vertical-blank interrupt (BIOS pad polling)
	                                            during the block; the sound timer keeps going */
	SIO_BAUD(0) = 0x88;                   /* header always at 250 kHz */
	SIO_CTRL(0) = 0x0010;
	spin(150);
	SIO_CTRL(0) = 0x1003;
	spin(120);
	while (SIO_STAT(0) & 0x0002) (void) SIO_DATA(0);

	if (sio_byte(0x81, 1) < 0) { err = BUS_NOACK; goto out; }
	if (sio_byte(cmd, 1) < 0) { err = BUS_NOACK; goto out; }
	if (sio_byte(0x00, 1) != 0x5A) { err = BUS_HDR; goto out; }
	if (sio_byte(blk >> 8, 1) != 0x5D) { err = BUS_HDR; goto out; }
	if (sio_byte(blk & 0xFF, 1) < 0) { err = BUS_HDR; goto out; }
	SIO_BAUD(0) = baud;                   /* data part at the chosen speed */
	uint8_t chk = (blk >> 8) ^ (blk & 0xFF);
	for (int i = 0; i < 256; i++) {
		r = sio_byte(0x00, 1);
		if (r < 0) { err = BUS_DATA; goto out; }
		dst[i] = r;
		chk ^= r;
	}
	r = sio_byte(0x00, 1);
	if (r != chk) { err = BUS_CHK; goto out; }
	r = sio_byte(0x00, 0);
	if (r != 'G') err = BUS_END;
out:
	SIO_CTRL(0) = 0x0000;
	IRQ_STAT = (uint16_t) ~(1 << 7);
	IRQ_MASK = mask;
	spin(60);
	return err;
}

/* Diagnostics: 81 cmd 00 00 00 00 00 00, keeping each reply and whether it was ACKed. */
static uint8_t probe_rx[2][8], probe_ack[2][8];

static void probe(int k, uint8_t cmd) {
	SIO_BAUD(0) = 0x88;
	SIO_CTRL(0) = 0x0010; spin(150);
	SIO_CTRL(0) = 0x1003; spin(120);
	while (SIO_STAT(0) & 0x0002) (void) SIO_DATA(0);
	for (int i = 0; i < 8; i++) {
		int r = sio_byte(i == 0 ? 0x81 : i == 1 ? cmd : 0x00, 1);
		if (r == -2) r = SIO_DATA(0);
		probe_rx[k][i] = r < 0 ? 0xEE : r;
		probe_ack[k][i] = ack_seen;
		SIO_CTRL(0) = 0x1013; IRQ_STAT = (uint16_t) ~(1 << 7);
	}
	SIO_CTRL(0) = 0x0000;
	spin(200);
}

void bus_probe_print(void) {
	static int done;
	if (!done) { probe(0, 'R'); probe(1, 'F'); done = 1; }
	for (int k = 0; k < 2; k++) {
		FntPrint(-1, " %c:", k ? 'F' : 'R');
		for (int i = 0; i < 8; i++) FntPrint(-1, " %02X%c", probe_rx[k][i], probe_ack[k][i] ? '+' : '-');
		FntPrint(-1, "\n");
	}
}
