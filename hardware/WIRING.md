# Wiring: PSone memory-card slot 1 → RP2040-Zero

This is how **my** PSone SCPH-102 is wired, tested only on that console. Other models have different
boards: find the memory-card connector's pins on your own board and check them with a meter.

The wires are soldered inside the console to the back of memory-card slot 1 (connector CN101: its
row of solder joints, **not** the controller row). The Zero itself sits outside the case, so it's easy
to reach for flashing and troubleshooting.

| CN101 pin | Signal | RP2040-Zero |
|---|---|---|
| 1 | DATA (card → console) | GP9 |
| 2 | CMD (console → card) | GP10 |
| 3 | +7.6 V | **never connect** |
| 4 | GND | GND |
| 5 | +3.3 V | **5V pin** (see below) |
| 6 | SEL / ATT | GP11 |
| 7 | CLK | GP12 |
| 8 | ACK (card → console) | GP13 |

Pin numbers are the ones printed on the PSone board next to CN101 (1 … 8). GP9–GP13 is PicoMemcard's
RP2040-Zero pin set. A standard Raspberry Pi Pico needs PicoMemcard's other pin set and a rebuild of
WZE Link (`inc/config.h`).

## The power wire: my change from PicoMemcard
PicoMemcard connects the console's 3.3 V to the Zero's **3V3** pin. I connect it to the **5V** pin
instead. Then the Zero's USB-C socket also carries power, so a MIDI keyboard can plug straight in.
- The keyboard gets about **3.3 V, not 5 V**. That works for my Pico 2 keyboard; many keyboards need
  5 V and may not start. Keyboards with their own power supply are untested.
- The Zero's own 3.3 V regulator is then fed 3.3 V. It runs fine on my board.
- If you don't need a USB keyboard, use PicoMemcard's original wiring (3V3 pin) and serial MIDI.
- Plug keyboards in through a **USB-C (male) to USB-A (female) OTG adapter** on the Zero. With a
  USB-C to USB-C cable some devices take charge themselves and nothing is heard (seen with the
  Teenage Engineering OP-Z, which still isn't recognised: it is a high-speed USB device).

## Safety
- **Measure before connecting:** with the console on, pin 5 must read about 3.3 V to ground.
- **Never connect pin 3** (7.6 V): it would damage the Zero.
- **Never plug the Zero into a computer while it's wired to the PSone.** The computer's 5 V would reach
  the console's 3.3 V supply. Disconnect the PSone wires (at least pin 5) before flashing.
- A MIDI keyboard on the USB-C socket is fine while it's wired.

## MIDI in
- **USB:** a class-compliant USB MIDI keyboard on the Zero's USB-C socket (see the power note above).
- **Serial (optional):** MIDI bytes at 31250 baud, **3.3 V logic**, into **GP1**, plus GND. This is a
  direct logic-level link (my keyboard sends from its GP0). A standard 5-pin DIN MIDI cable needs a
  proper MIDI input circuit with an optocoupler, which isn't covered here.
