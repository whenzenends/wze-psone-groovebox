# Wiring: PSone memory-card slot 1 → RP2040-Zero

As built and tested on a PSone SCPH-102. The wires are soldered inside the console to the back of
memory-card slot 1 (connector CN101, its row of joints, **not** the controller row). The Zero itself
sits outside the case so it's easy to reach.

| CN101 pin | Signal | RP2040-Zero |
|---|---|---|
| 1 | DATA (card → console, open-drain) | GP9 |
| 2 | CMD (console → card) | GP10 |
| 3 | +7.6 V | **never connect** |
| 4 | GND | GND |
| 5 | +3.3 V | **5V pin** (see below) |
| 6 | SEL / ATT | GP11 |
| 7 | CLK | GP12 |
| 8 | ACK (card → console, open-drain) | GP13 |

Pin numbers are the ones printed on the PSone board next to CN101 (1 … 8). GP9–13 is PicoMemcard's
RP2040-Zero pin set (its build for the standard Pico uses different pins).

## The power wire (my change from PicoMemcard)
PicoMemcard connects the console's 3.3 V to the Zero's **3V3** pin. I connect it to the **5V** pin
instead: then the Zero's USB-C socket also carries power, so a MIDI keyboard can plug straight in.
The keyboard gets 3.3 V, not 5 V: that works for my Pico 2 keyboard, but many keyboards need 5 V.

- Measure before connecting: with the console on, pin 5 must read about **3.3 V** to ground.
- **Never** plug the Zero into a computer while this wire is connected.

## MIDI in
- **USB:** a class-compliant MIDI keyboard on the Zero's USB-C socket (see the power note above).
- **Serial (optional):** MIDI at 31250 baud, 3.3 V logic, into **GP1**, plus GND.
