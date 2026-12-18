/* WZE Link 0.3: USB MIDI host. A class-compliant USB MIDI keyboard on the USB-C socket
 * feeds the same MIDI queue as the serial input (midi_in.c). Runs on core 0. */
#include "pico/stdlib.h"
#include "hardware/irq.h"
#include "tusb.h"
#include "midi_in.h"
#include "usb_midi_host.h"

static volatile bool connected = false;
static uint8_t dev_idx = 0;

void usb_midi_host_init(void) {
	tusb_rhport_init_t host_init = { .role = TUSB_ROLE_HOST, .speed = TUSB_SPEED_AUTO };
	tusb_init(BOARD_TUH_RHPORT, &host_init);
	irq_set_priority(USBCTRL_IRQ, 0xC0);         /* below the PS1 bus interrupt */
}

void usb_midi_host_task(void) { tuh_task(); }

bool usb_midi_host_connected(void) { return connected; }

/* 0.5.2: what the last USB event was, for the LED (0 none, 1 device seen, 2 MIDI ready, 3 unplugged) */
static volatile uint8_t usb_event = 0;
uint8_t usb_midi_host_event(void) { uint8_t e = usb_event; usb_event = 0; return e; }

void tuh_mount_cb(uint8_t daddr) { (void) daddr; if (usb_event != 2) usb_event = 1; }
void tuh_umount_cb(uint8_t daddr) { (void) daddr; usb_event = 3; }
void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *m) { (void) m; dev_idx = idx; connected = true; usb_event = 2; }
void tuh_midi_umount_cb(uint8_t idx) { (void) idx; connected = false; }

void tuh_midi_rx_cb(uint8_t idx, uint32_t xferred_bytes) {
	if (!xferred_bytes) return;
	uint8_t buf[48], cable = 0;
	uint32_t n;
	while ((n = tuh_midi_stream_read(idx, &cable, buf, sizeof(buf))) > 0)
		midi_in_feed(buf, n);                    /* every cable: a keyboard usually has one */
}

void tuh_midi_tx_cb(uint8_t idx, uint32_t xferred_bytes) { (void) idx; (void) xferred_bytes; }

/* WZE Link 0.5: a message from the PS1 to the keyboard, as SysEx F0 7D 57 <data> F7
 * (7D = the MIDI "non-commercial" ID, 57 = 'W'). Data is 7-bit already. */
bool usb_midi_host_send_msg(const volatile uint8_t *data, uint8_t len) {
	if (!connected) return false;
	uint8_t buf[3 + 64 + 1];
	uint32_t n = 0;
	buf[n++] = 0xF0; buf[n++] = 0x7D; buf[n++] = 0x57;
	for (uint8_t i = 0; i < len && i < 64; i++) buf[n++] = data[i] & 0x7F;
	buf[n++] = 0xF7;
	uint32_t sent = tuh_midi_stream_write(dev_idx, 0, buf, n);
	tuh_midi_write_flush(dev_idx);
	return sent == n;
}
