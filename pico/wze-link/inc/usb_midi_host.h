#ifndef __USB_MIDI_HOST_H__
#define __USB_MIDI_HOST_H__
#include <stdbool.h>
void usb_midi_host_init(void);      /* core 0 */
void usb_midi_host_task(void);      /* core 0, call often */
bool usb_midi_host_connected(void);
#endif
