/* Controller input (see input.h). */
#include <stdint.h>
#include <psxapi.h>
#include <psxpad.h>
#include <psxgpu.h>

#include "io/input.h"
#include "io/events.h"

static uint8_t pad_buff[2][34];
static uint16_t pad_last = 0;     /* last pad state seen (both ports OR-ed) */
static uint16_t state = 0;        /* button state rebuilt from events */
static int port_seen = 0;

/* ---- MIDI from WZE Link (0.2) ------------------------------------------------
 * After the hands-free boot the Pico answers as controller 1 with ID 0x23 and 6 bytes:
 * up to 2 MIDI events (status, data1, data2; status 0 = empty). Read once per frame in
 * the vertical-blank interrupt, right where the BIOS refreshes the pad buffers, and
 * marked as read so a buffer the BIOS didn't refresh is never read twice. */
#define WZE_MIDI_ID 0x23
static volatile uint32_t midi_last_ms, midi_link_frames;
static volatile uint8_t  test_pkt[6], test_pending;
extern volatile uint32_t sys_ms;

static void midi_event(uint8_t s, uint8_t a, uint8_t b) {
	if (!(s & 0x80)) return;
	uint8_t type = s & 0xF0, ch = s & 0x0F;
	if (type == 0x90 && b) ev_push(EV_NOTE_ON, a, b, ch);
	else if (type == 0x80 || type == 0x90) ev_push(EV_NOTE_OFF, a, 0, ch);
	else if (type == 0xB0) ev_push(EV_CC, a, b, ch);
	else return;
	midi_last_ms = sys_ms;
}

static volatile uint8_t raw_now[8], raw_events[8];   /* diagnostics: last reply, last reply with events */

static void midi_vsync(void) {
	const volatile uint8_t *b = pad_buff[0];
	for (int i = 0; i < 8; i++) raw_now[i] = b[i];
	if (b[0] == 0 && b[1] == WZE_MIDI_ID && ((b[2] & 0x80) || (b[5] & 0x80)))
		for (int i = 0; i < 8; i++) raw_events[i] = b[i];
	if (test_pending) {                          /* AUTOTEST: a fake packet instead of the bus */
		test_pending = 0;
		midi_event(test_pkt[0], test_pkt[1], test_pkt[2]);
		midi_event(test_pkt[3], test_pkt[4], test_pkt[5]);
		midi_link_frames = 50;
		return;
	}
	if (b[0] != 0 || b[1] != WZE_MIDI_ID) { if (midi_link_frames) midi_link_frames--; return; }
	midi_link_frames = 50;                       /* the link counts as alive for ~1 s */
	midi_event(b[2], b[3], b[4]);
	midi_event(b[5], b[6], b[7]);
	pad_buff[0][1] = 0xFF;                       /* read: wait for the BIOS's next refresh */
}

static void (*cc_cb)(int cc, int val, int ch);
void input_set_cc_cb(void (*cb)(int cc, int val, int ch)) { cc_cb = cb; }

void input_midi_inject(const uint8_t pkt[6]) {
	for (int i = 0; i < 6; i++) test_pkt[i] = pkt[i];
	test_pending = 1;
}
int input_midi_link(void) { return midi_link_frames > 0; }
void input_port1_raw(uint8_t now[8], uint8_t last_events[8]) {
	for (int i = 0; i < 8; i++) { now[i] = raw_now[i]; last_events[i] = raw_events[i]; }
}
uint32_t input_midi_last_ms(void) { return midi_last_ms; }

void input_init(void) {
	InitPAD(pad_buff[0], 34, pad_buff[1], 34);
	StartPAD();
	ChangeClearPAD(0);
	VSyncCallback(midi_vsync);
}

static int pad_ok(const PADTYPE *p) {
	return !p->stat && (p->type == PAD_ID_DIGITAL || p->type == PAD_ID_ANALOG ||
	                    p->type == PAD_ID_ANALOG_STICK);
}

/* Read both ports; buttons from both are combined. Analog sticks from the first analog pad. */
static uint16_t poll_pads(Input *in) {
	uint16_t down = 0;
	for (int port = 0; port < 2; port++) {
		const PADTYPE *p = (const PADTYPE *) pad_buff[port];
		if (!pad_ok(p)) continue;
		down |= (uint16_t) ~p->btn;
		port_seen = port + 1;
		if (p->type != PAD_ID_DIGITAL && !in->analog) {
			in->analog = 1;
			in->lx = p->ls_x - 128; in->ly = p->ls_y - 128;
			in->rx = p->rs_x - 128; in->ry = p->rs_y - 128;
		}
	}
	return down;
}

Input input_frame(void (*note_cb)(int on, int note, int vel, int ch)) {
	Input in = { 0, 0, 0, 0, 0, 0, 0 };
	uint16_t now = poll_pads(&in);
	uint16_t changed = now ^ pad_last;
	for (int b = 0; b < 16; b++)
		if (changed & (1u << b)) ev_push((now >> b) & 1 ? EV_BTN_DOWN : EV_BTN_UP, b, 0, 0);
	pad_last = now;

	WzeEvent e;
	while (ev_pop(&e)) {
		switch (e.type) {
		case EV_BTN_DOWN: state |= 1u << e.a; in.pressed |= 1u << e.a; break;
		case EV_BTN_UP:   state &= ~(1u << e.a); break;
		case EV_NOTE_ON:  if (note_cb) note_cb(e.b != 0, e.a, e.b, e.c); break;
		case EV_NOTE_OFF: if (note_cb) note_cb(0, e.a, 0, e.c); break;
		case EV_CC:
			if (note_cb && (e.a == 120 || e.a == 123)) note_cb(0, 255, 0, e.c);  /* all notes off */
			if (cc_cb) cc_cb(e.a, e.b, e.c);
			break;
		default: break;
		}
	}
	in.down = state | in.pressed;   /* a press and release in the same frame still counts */
	return in;
}

int input_any_pressed(void) { return input_frame(0).pressed != 0; }

int input_port(void) { return port_seen; }

/* Raw state of one port (0 or 1) for diagnostics: buttons held, pad type
 * (0xff = nothing connected), analog sticks (-128..127, 0 if digital). */
uint16_t input_port_raw(int port, int *type, int8_t stick[4]) {
	const PADTYPE *p = (const PADTYPE *) pad_buff[port & 1];
	stick[0] = stick[1] = stick[2] = stick[3] = 0;
	if (p->stat) { *type = 0xff; return 0; }
	*type = p->type;
	if (p->type == PAD_ID_ANALOG || p->type == PAD_ID_ANALOG_STICK) {
		stick[0] = p->ls_x - 128; stick[1] = p->ls_y - 128;
		stick[2] = p->rs_x - 128; stick[3] = p->rs_y - 128;
	}
	return (uint16_t) ~p->btn;
}
