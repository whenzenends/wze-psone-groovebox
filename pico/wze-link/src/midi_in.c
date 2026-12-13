/* WZE Link 0.2: serial MIDI input (see midi_in.h). */
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "midi_in.h"
#include "config.h"

#define QLEN 64                                   /* events, power of two */
static volatile uint8_t q[QLEN][3];
static volatile uint32_t head = 0, tail = 0;      /* head: core 0 writes, tail: core 1 writes */
static volatile uint32_t received = 0;

/* One parser per source (serial interrupt, USB host task) so their bytes never mix. */
typedef struct { uint8_t running, d1, have; } Parser;
static Parser p_uart, p_usb;

static void push(uint8_t s, uint8_t a, uint8_t b) {
	uint32_t h = head;
	if (h - tail >= QLEN) return;                 /* full: drop the newest */
	q[h & (QLEN - 1)][0] = s; q[h & (QLEN - 1)][1] = a; q[h & (QLEN - 1)][2] = b;
	__dmb();
	head = h + 1;
	received++;
}

static void parse(Parser *p, uint8_t c) {
	if (c >= 0xF8) return;                        /* realtime (clock, start, stop): ignored */
	if (c & 0x80) {                               /* status byte */
		p->running = (c < 0xF0) ? c : 0;          /* system messages cancel running status */
		p->have = 0;
		return;
	}
	if (!p->running) return;
	uint8_t type = p->running & 0xF0;
	if (type == 0xC0 || type == 0xD0) return;     /* 1-byte messages we don't use */
	if (!p->have) { p->d1 = c; p->have = 1; return; }
	p->have = 0;
	if (type == 0x80 || type == 0x90 || type == 0xB0) push(p->running, p->d1, c);
}

static void on_uart_rx(void) {
	while (uart_is_readable(uart0)) parse(&p_uart, (uint8_t) uart_getc(uart0));
}

void midi_in_init(void) {
	uart_init(uart0, MIDI_BAUD);
	gpio_set_function(MIDI_RX_PIN, GPIO_FUNC_UART);
	gpio_pull_up(MIDI_RX_PIN);                    /* idle high when nothing is connected */
	uart_set_format(uart0, 8, 1, UART_PARITY_NONE);
	uart_set_fifo_enabled(uart0, true);
	irq_set_exclusive_handler(UART0_IRQ, on_uart_rx);
	irq_set_priority(UART0_IRQ, 0xC0);           /* below the PS1 bus interrupt */
	irq_set_enabled(UART0_IRQ, true);
	uart_set_irq_enables(uart0, true, false);
}

bool __not_in_flash_func(midi_in_pop)(uint8_t ev[3]) {
	uint32_t t = tail;
	if (t == head) return false;
	__dmb();
	ev[0] = q[t & (QLEN - 1)][0]; ev[1] = q[t & (QLEN - 1)][1]; ev[2] = q[t & (QLEN - 1)][2];
	tail = t + 1;
	return true;
}

uint32_t midi_in_count(void) { return received; }

/* bytes from another source on core 0 (the USB host): the serial interrupt is held off
 * while each byte goes in, so both can share the queue */
void midi_in_feed(const uint8_t *b, uint32_t n) {
	for (uint32_t i = 0; i < n; i++) {
		uint32_t s = save_and_disable_interrupts();
		parse(&p_usb, b[i]);
		restore_interrupts(s);
	}
}
