/* Modified by WhenZenEnds for WZE Link (2026), from PicoMemcard v1.0.0 by dangiu. GPL v3. Changes: see WZE-LINK.md. */
#ifndef __LED_H__
#define __LED_H__

#include "pico/stdlib.h"

void led_init();
void led_output_sync_status(bool out_of_sync);
void led_blink_error(int amount);
void led_hands_free(bool active);
void led_midi(bool on);
void led_usb(uint8_t event);   /* 0.5.2: white = USB device, cyan = MIDI ready, red = unplugged */

#endif