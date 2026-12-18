// ===== WZE-50 MIDI 1.2.1 =====
// The Yamaha PSS-50 keys as a MIDI keyboard for the WZE PSone Groovebox, now with the encoder and
// the OLED. Same wiring as WZE-50 Studio (keys GP2-13, SHIFT GP22, encoder GP14/19 + click GP15,
// OLED SSD1306 on GP20/21). Everything goes out as:
//   USB MIDI  - plug into WZE Link's USB-C (PSone Groovebox), a Mac, an iPad...
//   serial    - GP0, 31250 baud (3-wire link to WZE Link GP1)
//
// Keys:    play = note on/off (all 32 keys, velocity 100, MIDI channel 1)
//          SHIFT + key = shortcut: note on/off on MIDI channel 16, note number = key (0..31)
//          SHIFT press/release = CC 1 on channel 16 (127 / 0): hold it alone for the key map
// Encoder (all on channel 16; values 65 = one click up/right/next, 63 = one click down/left/back):
//          turn            = CC 2 in UP/DOWN mode, CC 3 in LEFT/RIGHT mode
//          click           = X: CC 7 127 then 0, sent when you let go (1.2.1)
//          hold click      = CC 5 127: back to HOME
//          SHIFT + turn    = CC 6: track (Groovebox 1.2: L2 / R2)
//          SHIFT + click   = switch UP/DOWN <-> LEFT/RIGHT, sent as CC 4 (0 / 127) (1.2.1)
//          Pages: in LEFT/RIGHT mode, turning past the last value turns the page.
// Screen:  the Groovebox sends what is selected (WZE Link 0.5, SysEx F0 7D 57 "where|what|value|flags" F7):
//          shown large on the OLED. With no Groovebox for 3 s: the WhenZenEnds logo.
//
// Board: Raspberry Pi Pico 2   Tools > USB Stack: "Adafruit TinyUSB"   Library: U8g2
// Core 0: keys, encoder, USB MIDI. Core 1: the OLED (drawing it never delays a key).
#include <Adafruit_TinyUSB.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "logo.h"

// ---- pins (as WZE-50 Studio's config.h) ----
const uint8_t RET_FIRST_PIN = 2;                        // GP2-GP7: key matrix returns (pulled up)
const uint8_t GRP_PINS[6]   = { 8, 9, 10, 11, 12, 13 }; // key matrix groups (driven low one at a time)
const uint8_t PIN_SHIFT     = 22;
const uint8_t PIN_MIDI_TX   = 0;                        // GP0 = Serial1 TX
const uint8_t PIN_ENC_A     = 14, PIN_ENC_B = 19, PIN_ENC_SW = 15;
const uint8_t PIN_SDA       = 20, PIN_SCL = 21;
#define OLED_SSD1306 1                                  // 0.96" SSD1306 = 1, 1.3" SH1106 = 0
const uint32_t OLED_BUS_HZ  = 1000000;

// ---- settings ----
const int     NUM_KEYS   = 32;
const int     BASE_NOTE  = 53;     // key 1 = F3, as in WZE-50 Studio
const uint8_t MIDI_CH    = 0;      // 0 = channel 1 (Groovebox: plays the synth)
const uint8_t SHORT_CH   = 15;     // 15 = channel 16: shortcuts, encoder
const uint8_t VELOCITY   = 100;
const int     PRESS_MS   = 2;      // a contact must read closed this many scans (1 ms each) to play
const int     RELEASE_MS = 6;      // ... and open this many to stop
const int     ENC_DIR    = 1;      // turns the wrong way? -1
const int     ENC_STEPS  = 4;      // pulses per click (try 2)
const uint32_t HOLD_MS   = 500;    // click held this long = HOME
const uint32_t IDLE_MS   = 3000;   // no message from the Groovebox this long = logo

#if OLED_SSD1306
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
#else
U8G2_SH1106_128X64_NONAME_F_HW_I2C  u8g2(U8G2_R0, U8X8_PIN_NONE);
#endif

Adafruit_USBD_MIDI usbMidi;
uint8_t  playing[NUM_KEYS];         // note each key started (0 = silent)
bool     shortcut[NUM_KEYS];        // key went down with SHIFT (sent on channel 16)
bool     shiftWas = false;
uint8_t  closedFor[NUM_KEYS], openFor[NUM_KEYS];
uint32_t ledOff = 0, lastScan = 0;

// ---- shared with core 1 (the screen) ----
volatile bool     modeLR = false;        // encoder moves LEFT/RIGHT (else UP/DOWN)
volatile bool     shiftNow = false;
volatile uint32_t statusSeq = 0;         // odd while core 0 is writing
volatile uint32_t statusAt = 0;          // millis() of the last message (0 = never)
char              statusBuf[64];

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
void sendCC(uint8_t cc, uint8_t v) { sendMidi(0xB0 | SHORT_CH, cc, v); }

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

// ---- encoder (the same quadrature decoder as WZE-50 Studio) ----
volatile int32_t encRaw = 0;
volatile uint8_t encState = 0;
void encISR() {
  static const int8_t T[16] = { 0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0 };
  uint32_t g = gpio_get_all();
  uint8_t s = (((g >> PIN_ENC_A) & 1) << 1) | ((g >> PIN_ENC_B) & 1);
  encRaw += T[(encState << 2) | s];
  encState = s;
}

void encoderPoll(uint32_t now, bool shift) {
  static int32_t used = 0;
  int32_t det = (encRaw - used) / ENC_STEPS;
  if (det) {
    used += det * ENC_STEPS;
    det *= ENC_DIR;
    uint8_t cc = shift ? 6 : modeLR ? 3 : 2;
    while (det > 0) { sendCC(cc, 65); det--; }
    while (det < 0) { sendCC(cc, 63); det++; }
  }
  // click (1.2.1): short = X, held = HOME, with SHIFT = switch UP/DOWN <-> LEFT/RIGHT
  static bool swPrev = false, held = false, asMode = false;
  static uint32_t swT = 0, downAt = 0;
  bool sw = !digitalRead(PIN_ENC_SW);
  if (sw != swPrev && now - swT > 25) {
    swPrev = sw; swT = now;
    if (sw) { downAt = now; held = false; asMode = shift; }
    else if (asMode) { modeLR = !modeLR; sendCC(4, modeLR ? 127 : 0); }
    else if (!held) { sendCC(7, 127); sendCC(7, 0); }
  }
  if (sw && swPrev && !asMode && !held && now - downAt > HOLD_MS) { held = true; sendCC(5, 127); }
}

// ---- SysEx from the Groovebox (through WZE Link): F0 7D 57 text F7 ----
void usbPoll(uint32_t now) {
  static uint8_t sx[72]; static int n = 0; static bool in = false;
  uint8_t p[4];
  while (usbMidi.readPacket(p)) {
    uint8_t cin = p[0] & 0x0F, cnt = 0;
    if (cin == 0x4 || cin == 0x7) cnt = 3; else if (cin == 0x6) cnt = 2; else if (cin == 0x5) cnt = 1; else continue;
    for (int i = 1; i <= cnt; i++) {
      uint8_t b = p[i];
      if (b == 0xF0) { in = true; n = 0; continue; }
      if (!in) continue;
      if (b == 0xF7) {
        in = false;
        if (n >= 2 && sx[0] == 0x7D && sx[1] == 0x57) {
          statusSeq++;                                    // odd: core 1 waits
          __sync_synchronize();
          int len = n - 2; if (len > 63) len = 63;
          memcpy(statusBuf, sx + 2, len); statusBuf[len] = 0;
          statusAt = now ? now : 1;
          __sync_synchronize();
          statusSeq++;
        }
        continue;
      }
      if (n < (int)sizeof sx) sx[n++] = b;
    }
  }
}

// ---- core 0: keys, encoder, USB ----
void setup() {
  for (int p = 0; p < 6; p++) pinMode(RET_FIRST_PIN + p, INPUT_PULLUP);
  for (int g = 0; g < 6; g++) pinMode(GRP_PINS[g], INPUT);
  pinMode(PIN_SHIFT, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(PIN_ENC_A, INPUT_PULLUP); pinMode(PIN_ENC_B, INPUT_PULLUP); pinMode(PIN_ENC_SW, INPUT_PULLUP);
  encState = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), encISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), encISR, CHANGE);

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
  uint32_t now = millis();
  if (ledOff && now > ledOff) { digitalWrite(LED_BUILTIN, LOW); ledOff = 0; }
  usbPoll(now);

  if (now == lastScan) return;                          // scan once a millisecond
  lastScan = now;

  bool shift = digitalRead(PIN_SHIFT) == LOW;
  shiftNow = shift;
  if (shift != shiftWas) { shiftWas = shift; sendCC(1, shift ? 127 : 0); }
  encoderPoll(now, shift);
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

// ---- core 1: the screen ----
// split "where|what|value|flags" into its 4 parts
static void split(char *s, char *part[4]) {
  int k = 0; part[0] = s;
  for (char *c = s; *c && k < 3; c++) if (*c == '|') { *c = 0; part[++k] = c + 1; }
  for (int i = k + 1; i < 4; i++) part[i] = (char *)"";
}

static void drawMode(int x, int y, bool lr) {           // a small double arrow: which way the knob moves
  if (lr) { u8g2.drawHLine(x, y + 4, 9); u8g2.drawLine(x, y + 4, x + 2, y + 2); u8g2.drawLine(x, y + 4, x + 2, y + 6);
            u8g2.drawLine(x + 8, y + 4, x + 6, y + 2); u8g2.drawLine(x + 8, y + 4, x + 6, y + 6); }
  else    { u8g2.drawVLine(x + 4, y, 9); u8g2.drawLine(x + 4, y, x + 2, y + 2); u8g2.drawLine(x + 4, y, x + 6, y + 2);
            u8g2.drawLine(x + 4, y + 8, x + 2, y + 6); u8g2.drawLine(x + 4, y + 8, x + 6, y + 6); }
}

static void drawLogo() {
  u8g2.drawBitmap((128 - WZE_LOGO_W) / 2, 1, WZE_LOGO_BPR, WZE_LOGO_H, WZE_LOGO);
  u8g2.setFont(u8g2_font_5x7_tr);
  const char *name = "WHENZENENDS";
  u8g2.drawStr((128 - u8g2.getStrWidth(name)) / 2, 62, name);
}

static void drawStatus(const char *msg) {
  char s[64]; memcpy(s, msg, sizeof s); s[63] = 0;     // split() cuts its copy, never the shown text
  char *p[4]; split(s, p);
  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr(0, 7, p[0]);                             // where: HOME, SND > ENV ...
  int x = 118;
  drawMode(x, 0, modeLR);
  if (strchr(p[3], 'R')) { x -= 9; u8g2.drawDisc(x + 3, 4, 3); }        // recording
  if (strchr(p[3], 'P')) { x -= 9; u8g2.drawTriangle(x, 0, x, 8, x + 6, 4); }   // playing
  if (shiftNow) { x -= 22; u8g2.drawStr(x, 7, "SHFT"); }
  u8g2.drawHLine(0, 10, 128);
  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(0, 24, p[1]);                            // what: ATTACK, SPREAD, a pop-up...
  u8g2.setFont(u8g2_font_logisoso22_tr);
  if (u8g2.getStrWidth(p[2]) > 128) u8g2.setFont(u8g2_font_10x20_tr);
  if (u8g2.getStrWidth(p[2]) > 128) u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(0, 60, p[2]);                            // value, large
}

void setup1() {
  Wire.setSDA(PIN_SDA); Wire.setSCL(PIN_SCL);
  u8g2.setBusClock(OLED_BUS_HZ);
  u8g2.begin();
}

void loop1() {
  static uint32_t lastSeq = 0xFFFFFFFF, lastDraw = 0;
  static bool wasIdle = false, wasLR = false, wasShift = false;
  static char shown[64];
  uint32_t now = millis();
  bool idle = !statusAt || now - statusAt > IDLE_MS;
  uint32_t seq = statusSeq;
  bool changed = seq != lastSeq || idle != wasIdle || modeLR != wasLR || shiftNow != wasShift;
  if (!changed || (seq & 1) || now - lastDraw < 30) { delay(2); return; }
  if (!idle) {                                          // copy the message while core 0 isn't writing it
    memcpy(shown, statusBuf, sizeof shown);
    __sync_synchronize();
    if (statusSeq != seq) return;                       // it changed meanwhile: try again
  }
  lastSeq = seq; wasIdle = idle; wasLR = modeLR; wasShift = shiftNow; lastDraw = now;
  u8g2.clearBuffer();
  if (idle) drawLogo(); else drawStatus(shown);
  u8g2.sendBuffer();
}
