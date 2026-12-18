#ifndef __USB_MIDI_HOST_H__
#define __USB_MIDI_HOST_H__
#include <stdbool.h>
void usb_midi_host_init(void);      /* core 0 */
void usb_midi_host_task(void);      /* core 0, call often */
bool usb_midi_host_connected(void);
bool usb_midi_host_send_msg(const volatile uint8_t *data, uint8_t len);   /* core 0: PS1 -> keyboard (0.5) */
uint8_t usb_midi_host_event(void); /* 0.5.2: 0 none, 1 USB device, 2 MIDI ready, 3 unplugged */
#endif
