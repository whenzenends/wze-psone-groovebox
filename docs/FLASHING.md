# Flashing the RP2040-Zero

You need the two files in `downloads/`. Flash the firmware once, then the card image (and again
whenever there's a new version of the program). Flashing the firmware keeps the card image, and the
other way round.

> **Safety first.** Never plug the Zero into a computer while it's wired to the PSone: the
> computer's 5 V would reach the console's 3.3 V supply. Disconnect the PSone wires (at least the
> 3.3 V wire, CN101 pin 5) first. See `hardware/WIRING.md`.

1. Switch the PSone off. Disconnect the Zero from the PSone wires and unplug the MIDI keyboard.
2. Hold the Zero's **BOOT** button and plug it into your computer. A drive called **RPI-RP2** appears.
3. Copy `WZE-Link-0.5.2-RP2040-Zero.uf2` onto it. The drive disappears when it's done.
4. Wait until it has restarted, then repeat steps 2–3 with `WZE-Groovebox-1.2.2-BIOS-4.5-slot1.uf2`
   (the card with the WZE loader, and the Groovebox in the file area).
5. Unplug from the computer, reconnect the PSone wires and the keyboard, and switch the PSone on.

On macOS, step 3 from Terminal: `ls /Volumes/RPI-RP2` (the drive must be there), then
`cp WZE-Link-0.5.2-RP2040-Zero.uf2 /Volumes/RPI-RP2/`. If the old program still starts afterwards,
the second copy didn't reach the Zero: repeat step 4.

The Groovebox needs WZE Link **0.4 or newer** (it reads the program from the file area).

**The card image only works on BIOS 4.5 (PSone SCPH-102, PAL).** For another BIOS, build an image as
described in `pico/card-image/README.md`.

## What you should see
1. No disc in the console. The Zero's LED turns **blue**: it acts as a controller in port 1 and opens
   the Memory Card screen for you.
2. FreePSXBoot starts, a thin loading bar runs for about 5 seconds, then the WhenZenEnds intro plays.
   During the intro the WZE loader reads the Groovebox from the Zero (about 3 seconds), and the
   Groovebox starts on HOME as soon as the intro ends.
3. The LED flashes **purple** when MIDI notes go through. When a USB device is plugged in it shows
   **white** (seen, no MIDI), **cyan** (MIDI ready) or **red** (unplugged) for 2 seconds.

Use your game controller in **port 2**: port 1 is used by the Zero.

## If it doesn't work
| What you see | Check |
|---|---|
| The normal Memory Card screen, nothing starts | the wiring (a loose data wire does exactly this); that the card image matches your BIOS |
| A text screen after the intro ("NO VALID REPLY FROM WZE LINK", "CRC WRONG" ...) | WZE Link is older than 0.4, or a loose wire (the screen shows a bus check); "NO FILES" / "NOT FOUND": flash the Groovebox UF2 again |
| The LED never turns blue | the 3.3 V and GND wires; that the firmware was flashed |
| The menu doesn't react | other BIOS menus are untested; open Memory Card yourself with a pad in port 2 |
| No sound from the keyboard | that it's class-compliant USB MIDI and starts on 3.3 V; SETTINGS > MIDI channel (default: any) |
