# Flashing the RP2040-Zero

You need the two files in `downloads/`. Flash the firmware once, then the card image (again whenever
there is a new version of the program).

> **Safety first.** Never plug the Zero into a computer while it is wired to the PSone's power:
> the computer's 5 V would reach the console's 3.3 V supply. Disconnect the 3.3 V wire first.

1. Disconnect the PSone's 3.3 V wire from the Zero (and unplug the MIDI keyboard).
2. Hold **BOOT** and plug the Zero into your computer. A drive called **RPI-RP2** appears.
3. Copy `WZE-Link-0.3-RP2040-Zero.uf2` onto it. The drive disappears when it's done.
4. Repeat steps 2–3 with `WZE-Groovebox-1.0-card-image-BIOS-4.5-slot1.uf2`.
5. Unplug, reconnect the 3.3 V wire and the keyboard, switch the PSone on.

On macOS, step 3 from Terminal: `cp WZE-Link-0.3-RP2040-Zero.uf2 /Volumes/RPI-RP2/`

## What you should see
The Zero's LED is blue while it opens the memory card screen for you, then the WhenZenEnds intro
plays and WZE Groovebox starts. The LED flashes purple when MIDI notes go through.
Use your controller in **port 2**: port 1 is shared with the Zero.

If you only get the normal memory card screen, check the wiring first (a loose data wire does exactly that).

## Other consoles
The card image is built for **BIOS 4.5 (PAL)**. Other BIOS versions need a card image built for them
with the FreePSXBoot builder (see `pico/card-image/README.md`); they are untested.
