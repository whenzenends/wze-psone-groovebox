// ===== WZE-50 MIDI =====
// The Yamaha PSS-50 keys as a plain MIDI keyboard. Nothing else: no sound, no screen.
// Same wiring as WZE-50 Studio (keys GP2-13, SHIFT GP22). Every key goes out as:
//   USB MIDI  - plug into WZE Link's USB-C (PSone Groovebox), a Mac, an iPad...
//   serial    - GP0, 31250 baud (3-wire link to WZE Link GP1)
// Keys:  play = note on/off (all 32 keys, polyphonic, velocity 100, MIDI channel 1)
//        SHIFT + key = shortcut: note on/off on MIDI channel 16, note number = key (0..31).
//                      WZE Groovebox 1.0 reads these (octave, presets, user slots, reverb types...).
//        SHIFT press/release = CC 1 on channel 16 (127 / 0): hold it alone for the key map.
// The Pico's LED flashes on every note.
//
// Board: Raspberry Pi Pico 2      Tools > USB Stack: "Adafruit TinyUSB"   (needed for USB MIDI)
#include <Adafruit_TinyUSB.h>

// ---- pins (as WZE-50 Studio) ----
const uint8_t RET_FIRST_PIN = 2;                       // GP2-GP7: key matrix returns (pulled up)
const uint8_t GRP_PINS[6]   = { 8, 9, 10, 11, 12, 13 }; // key matrix groups (driven low one at a time)
const uint8_t PIN_SHIFT     = 22;
const uint8_t PIN_MIDI_TX   = 0;                        // GP0 = Serial1 TX

// ---- settings ----
const int     NUM_KEYS   = 32;
const int     BASE_NOTE  = 53;     // key 1 = F3, as in WZE-50 Studio
const uint8_t MIDI_CH    = 0;      // 0 = channel 1 (Groovebox: plays the selected track)
const uint8_t SHORT_CH   = 15;     // 15 = channel 16: SHIFT + key shortcuts
const uint8_t VELOCITY   = 100;
const int     PRESS_MS   = 2;      // a contact must read closed this many scans (1 ms each) to play
const int     RELEASE_MS = 6;      // ... and open this many to stop

Adafruit_USBD_MIDI usbMidi;
uint8_t  playing[NUM_KEYS];         // note each key started (0 = silent)
bool     shortcut[NUM_KEYS];        // key went down with SHIFT (sent on channel 16)
bool     shiftWas = false;
uint8_t  closedFor[NUM_KEYS], openFor[NUM_KEYS];
uint32_t ledOff = 0, lastScan = 0;

void sendMidi(uint8_t status, uint8_t d1, uint8_t d2) {
  uint8_t m[3] = { status, d1, d2 };
  Serial1.write(m, 3);
  if (TinyUSBDevice.mounted()) {
    uint8_t pkt[4] = { (uint8_t)(status >> 4), status, d1, d2 };   // USB-MIDI: cable 0 + code index
    usbMidi.writePacket(pkt);
  }
  digitalWrite(LED_BUILTIN, HIGH);
  ledOff = millis() + 30;
}

void allNotesOff() {
  for (int k = 0; k < NUM_KEYS; k++)
    if (playing[k]) { sendMidi(0x80 | MIDI_CH, playing[k], 0); playing[k] = 0; }
}

// read the whole 32-key matrix: bit k = key k held
uint32_t scanKeys() {
  uint32_t raw = 0;
  for (int g = 0; g < 6; g++) {
    pinMode(GRP_PINS[g], OUTPUT);
    digitalWrite(GRP_PINS[g], LOW);
    delayMicroseconds(3);                               // let the lines settle
    uint32_t r = (~gpio_get_all() >> RET_FIRST_PIN) & 0x3F;
    pinMode(GRP_PINS[g], INPUT);
    for (int p = 0; p < 6; p++) {
      int k = g * 6 + p - 4;                            // same key numbering as WZE-50 Studio
      if (k >= 0 && k < NUM_KEYS && ((r >> p) & 1)) raw |= 1u << k;
    }
  }
  return raw;
}

void setup() {
  for (int p = 0; p < 6; p++) pinMode(RET_FIRST_PIN + p, INPUT_PULLUP);
  for (int g = 0; g < 6; g++) pinMode(GRP_PINS[g], INPUT);
  pinMode(PIN_SHIFT, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);

  Serial1.setTX(PIN_MIDI_TX);
  Serial1.begin(31250);

  usbMidi.begin();
  if (TinyUSBDevice.mounted()) {                        // USB came up before setup(): re-enumerate as MIDI
    TinyUSBDevice.detach();
    delay(20);
    TinyUSBDevice.attach();
  }
}

void loop() {
#ifdef TINYUSB_NEED_POLLING_TASK
  TinyUSBDevice.task();
#endif
  if (ledOff && millis() > ledOff) { digitalWrite(LED_BUILTIN, LOW); ledOff = 0; }

  uint32_t now = millis();
  if (now == lastScan) return;                          // scan once a millisecond
  lastScan = now;

  bool shift = digitalRead(PIN_SHIFT) == LOW;
  if (shift != shiftWas) { shiftWas = shift; sendMidi(0xB0 | SHORT_CH, 1, shift ? 127 : 0); }
  uint32_t raw = scanKeys();

  for (int k = 0; k < NUM_KEYS; k++) {
    bool held = (raw >> k) & 1;
    if (held) { openFor[k] = 0; if (closedFor[k] < 255) closedFor[k]++; }
    else      { closedFor[k] = 0; if (openFor[k] < 255) openFor[k]++; }

    if (held && closedFor[k] == PRESS_MS) {             // a new press
      if (shift) {                                      // SHIFT: a shortcut, never a note
        shortcut[k] = true;
        sendMidi(0x90 | SHORT_CH, k, VELOCITY);
      } else if (!playing[k]) {
        int n = BASE_NOTE + k;                          // octave is set on the PSone
        playing[k] = (uint8_t)n; sendMidi(0x90 | MIDI_CH, n, VELOCITY);
      }
    }
    if (!held && openFor[k] == RELEASE_MS && shortcut[k]) {  // shortcut key let go
      sendMidi(0x80 | SHORT_CH, k, 0);
      shortcut[k] = false;
    }
    if (!held && openFor[k] == RELEASE_MS && playing[k]) {   // let go
      sendMidi(0x80 | MIDI_CH, playing[k], 0);
      playing[k] = 0;
    }
  }
}
