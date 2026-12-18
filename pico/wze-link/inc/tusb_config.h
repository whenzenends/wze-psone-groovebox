/* Modified by WhenZenEnds for WZE Link (2026), from PicoMemcard v1.0.0 by dangiu. GPL v3. Changes: see WZE-LINK.md. */
/* WZE Link 0.3: TinyUSB as a USB HOST on the RP2040-Zero's USB-C socket, for USB MIDI
 * keyboards (class compliant). The socket must get 5 V from outside (see WZE-LINK.md):
 * the RP2040 can't make 5 V for the keyboard by itself. */
#ifndef _TUSB_CONFIG_H_
#define _TUSB_CONFIG_H_

#include "pico.h"                  /* __not_in_flash() for TinyUSB 0.21 with Pico SDK 1.5.1 */

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CFG_TUSB_MCU
#define CFG_TUSB_MCU              OPT_MCU_RP2040
#endif
#ifndef CFG_TUSB_OS
#define CFG_TUSB_OS               OPT_OS_NONE
#endif
#define CFG_TUSB_DEBUG            0

#define CFG_TUH_ENABLED           1
#define CFG_TUH_MAX_SPEED         OPT_MODE_FULL_SPEED
#define BOARD_TUH_RHPORT          0

#define CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_ALIGN        __attribute__ ((aligned(4)))

#define CFG_TUH_ENUMERATION_BUFSIZE 1024   /* 0.5.1: big composite devices (OP-Z) */
#define CFG_TUH_HUB               1                 /* keyboards with a built-in hub still work */
#define CFG_TUH_DEVICE_MAX        (3 * CFG_TUH_HUB + 1)
#define CFG_TUH_MIDI              CFG_TUH_DEVICE_MAX

#ifdef __cplusplus
}
#endif

#endif
