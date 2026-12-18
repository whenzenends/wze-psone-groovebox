/* WZE Groovebox 1.1: messages from the PS1 to the MIDI keyboard.
 *
 * Port 1 is polled by the BIOS pad driver, which only sends fixed bytes, so a message can't
 * ride inside those polls. Instead it goes as its own short memory-card transaction, like the
 * WZE loader's file reads (14 Dec), to WZE Link 0.5, which passes it to the keyboard as USB MIDI:
 *   host: 81 'M' 00 LEN data*LEN chk 00     (chk = LEN ^ data)
 *   card: -- flag 5A 5D 00 00*LEN 00 'G'
 * It runs from the main loop at 250 kHz (~1.5 ms for 30 bytes). During it the vertical-blank
 * interrupt (where the BIOS polls the pads) and the bus interrupt are held back; the sound timer
 * keeps running. If WZE Link doesn't take messages (older firmware, a real card), it tries again
 * only every 5 s. */
#include <stdint.h>
#include <string.h>
#include <hwregs_c.h>

#include "io/link.h"

extern volatile uint32_t sys_ms;

static void spin(int n) { for (volatile int i = 0; i < n; i++) ; }

/* one byte out, one in; the byte is taken when the card's ACK arrives. -1 = no ACK */
static int sio_byte(uint8_t tx, int wait_ack) {
	int t = 20000;
	while (!(SIO_STAT(0) & 0x0001)) if (!--t) return -1;
	SIO_DATA(0) = tx;
	if (wait_ack) {
		t = 3000;
		while (!(SIO_STAT(0) & 0x0200)) if (!--t) return -1;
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

static int send(const char *msg, int len) {
	int ok = 0, r;
	uint16_t mask = IRQ_MASK;
	IRQ_MASK = mask & (uint16_t) ~((1 << 0) | (1 << 7));   /* no vertical blank, no bus IRQ */
	SIO_MODE(0) = 0x000D;
	SIO_BAUD(0) = 0x0088;
	SIO_CTRL(0) = 0x0010; spin(150);
	SIO_CTRL(0) = 0x1003; spin(120);
	while (SIO_STAT(0) & 0x0002) (void) SIO_DATA(0);
	uint8_t chk = (uint8_t) len;
	if (sio_byte(0x81, 1) < 0) goto out;
	if (sio_byte('M', 1) < 0) goto out;
	if (sio_byte(0x00, 1) != 0x5A) goto out;
	if (sio_byte((uint8_t) len, 1) != 0x5D) goto out;
	for (int i = 0; i < len; i++) {
		if (sio_byte((uint8_t) msg[i], 1) < 0) goto out;
		chk ^= (uint8_t) msg[i];
	}
	if (sio_byte(chk, 1) < 0) goto out;
	r = sio_byte(0x00, 0);
	ok = r == 'G';
out:
	SIO_CTRL(0) = 0x0000;
	IRQ_STAT = (uint16_t) ~(1 << 7);
	IRQ_MASK = mask;
	spin(60);
	return ok;
}

static char last[64];
static uint32_t last_ms, retry_ms;
static int working = 1;

int link_ok(void) { return working; }

void link_status(const char *status) {
	int len = (int) strlen(status);
	if (len > 60) len = 60;
	uint32_t now = sys_ms;
	if (!working && now < retry_ms) return;
	int changed = strncmp(status, last, 64) != 0;
	if (!changed && now - last_ms < 1000) return;       /* same status: once a second */
	if (changed && now - last_ms < 60) return;           /* not more than ~16 a second */
	last_ms = now;
	if (send(status, len)) { working = 1; strncpy(last, status, sizeof last - 1); }
	else { working = 0; retry_ms = now + 5000; last[0] = 0; }
}
