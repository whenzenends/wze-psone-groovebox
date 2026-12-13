/* WZE Link 0.3: USB MIDI host. A class-compliant USB MIDI keyboard on the USB-C socket
 * feeds the same MIDI queue as the serial input (midi_in.c). Runs on core 0. */
#include "pico/stdlib.h"
#include "hardware/irq.h"
#include "tusb.h"
#include "midi_in.h"
#include "usb_midi_host.h"

static volatile bool connected = false;

void usb_midi_host_init(void) {
	tusb_rhport_init_t host_init = { .role = TUSB_ROLE_HOST, .speed = TUSB_SPEED_AUTO };
	tusb_init(BOARD_TUH_RHPORT, &host_init);
	irq_set_priority(USBCTRL_IRQ, 0xC0);         /* below the PS1 bus interrupt */
}

void usb_midi_host_task(void) { tuh_task(); }

bool usb_midi_host_connected(void) { return connected; }

void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *m) { (void) idx; (void) m; connected = true; }
void tuh_midi_umount_cb(uint8_t idx) { (void) idx; connected = false; }

void tuh_midi_rx_cb(uint8_t idx, uint32_t xferred_bytes) {
	if (!xferred_bytes) return;
	uint8_t buf[48], cable = 0;
	uint32_t n;
	while ((n = tuh_midi_stream_read(idx, &cable, buf, sizeof(buf))) > 0)
		midi_in_feed(buf, n);                    /* every cable: a keyboard usually has one */
}

void tuh_midi_tx_cb(uint8_t idx, uint32_t xferred_bytes) { (void) idx; (void) xferred_bytes; }
