/* Modified by WhenZenEnds for WZE Link (2026), from PicoMemcard v1.0.0 by dangiu. GPL v3. Changes: see WZE-LINK.md. */
#include "memcard_simulator.h"
#include "stdio.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/pio.h"
#include "hardware/irq.h"
#include "psxSPI.pio.h"
#include "memory_card.h"
#include "led.h"
#include "pad.h"
#include "config.h"
#include "midi_in.h"
#include "usb_midi_host.h"

#define MEMCARD_TOP 0x81
#define MEMCARD_READ 0x52
#define MEMCARD_WRITE 0x57
#define MEMCARD_ID 0x53

#define PAD_TOP 0x01
#define PAD_READ 0x42

/* ---- WZE Link 0.4: file area ---------------------------------------------------
 * Read-only files in flash after the card storage, served in 256-byte blocks:
 *   host: 81 cmd 00 BH BL 00*256 00 00     (cmd 'F' = normal timing, 'Q' quick / 'V' very quick ACK)
 *   card: -- flag 5A 5D 00 data*256 chk end (chk = BH^BL^data, end 'G' ok / 'N' bad block)
 * 'Q' switches the bus state machines to a faster clock for the data part, so the
 * ACK comes ~5 us after each byte instead of ~15 us. Back to normal when SEL goes high. */
#define FILE_CMD_SLOW 0x46
#define FILE_CMD_FAST 0x51
#define FILE_CMD_VFAST 0x56				/* 'V': even quicker ACK (test3) */
#ifndef FILE_AREA_PTR
#define FILE_AREA_PTR ((const uint8_t *) 0x10060000)
#endif
#define FILE_AREA_BLOCKS 6656			/* 0x10060000 .. 0x10200000 */

/* ---- WZE Link 0.5: messages from the PS1 to the MIDI keyboard ------------------------
 *   host: 81 'M' 00 LEN data*LEN chk 00     (chk = LEN ^ data; data 7-bit, LEN <= 60)
 *   card: -- flag 5A 5D 00 00*LEN 00 end     (end 'G' = taken, 'N' = bad checksum or too long)
 * Core 0 sends each message to the USB keyboard as SysEx F0 7D 57 data F7 (7D = non-commercial
 * ID, 57 = 'W'). If core 0 hasn't sent the last one yet the new one is dropped; the PS1 repeats
 * its status every second, so nothing stays stale. */
#define MSG_CMD 0x4D
#define MSG_MAX 60
static uint8_t m_len, m_i, m_chk, m_ok, m_buf[MSG_MAX];
volatile uint8_t wze_msg[MSG_MAX], wze_msg_len;
volatile bool wze_msg_ready = false;
volatile uint32_t wze_msg_count = 0;
#define FAST_CLKDIV 20					/* 125 MHz / 20 = 6.25 MHz (normal: 50): ACK ~5 us after a byte */
#define VFAST_CLKDIV 10					/* 12.5 MHz: ACK ~2.5 us after a byte, 0.5 us long */
static const uint8_t f_zero[256];
static const uint8_t *f_ptr = f_zero;
static uint8_t f_cmd, f_bh, f_chk, f_end;
static uint16_t f_j;
static volatile bool f_fast_on = false;

uint smSelMonitor;
uint smCmdReader;
uint smDatReader;
uint smDatWriter;

uint offsetSelMonitor;
uint offsetCmdReader;
uint offsetDatWriter;
uint offsetDatReader;

memory_card_t mc;

enum states {
	MC_IDLE,
	MC_COMMAND,
	MC_SEND_ID,
	MC_RECV_ADDR,
	MC_EXECUTE_READ,
	MC_EXECUTE_WRITE,
	MC_EXECUTE_ID,
	MC_ABORT,
	MC_END,
	PAD_ACCESS,
	PAD_SNIFF,
	PE_ID,		/* WZE: emulated controller 1, after 0x01 */
	PE_DATA,	/* reply bytes (buttons, or MIDI events) */
	PE_END,
	F_HDR,		/* WZE 0.4: file block read, header bytes */
	F_DATA,		/* data, checksum, end byte */
	F_END,
	M_HDR,		/* WZE 0.5: message for the keyboard */
	M_DATA,
	M_END,
};

/* ---- WZE Link: hands-free boot ------------------------------------------------- */
volatile bool hf_armed = HF_ENABLED;		// answering as controller 1
volatile uint32_t hf_polls = 0;				// pad polls answered since armed
volatile uint32_t last_sel_ms = 0;			// last bus activity (for re-arming)
static uint16_t hf_buttons = 0xFFFF;		// active low, for the current poll
static uint8_t pe_data[6];					// what controller 1 sends after 0x5A
static uint8_t pe_len = 0, pe_k = 0;

static void __not_in_flash_func(hf_next_buttons)(void) {
	uint32_t n = hf_polls++;
	hf_buttons = 0xFFFF;
	if (n >= HF_GIVE_UP_POLLS) { hf_armed = false; return; }
	if (n < HF_START_POLLS) return;
	uint32_t c = (n - HF_START_POLLS) % HF_CYCLE_POLLS;
	if (c < 4) hf_buttons = UP;					// tap UP (cursor to Memory Card, harmless if already there)
	else if (c >= 14 && c < 18) hf_buttons = X;	// tap X (open Memory Card)
}

uint8_t current_state = MC_IDLE;
uint8_t next_state = MC_IDLE;
uint8_t command_state = MC_IDLE;
uint8_t checksum = 0x00;
uint8_t recv_checksum = 0x00;
uint8_t sm_byte_counter = 0;
uint16_t sm_address = 0x0000;
uint16_t sw_status = 0x0000;	// pad switch status
uint8_t id_data[] = {MC_ACK1, MC_ACK2, 0x04, 0x00, 0x00, 0x80};

_Noreturn void simulation_thread();

/**
 * @brief Interrupt handler called when SEL goes high
 * Notifies main thread to reset SMs and sim thread
 */
void __not_in_flash_func(pio0_irq0)() {
	// NOTE: This will not block core 1
	// Reset the state machines and sim thread, transaction has ended
	pio_set_sm_mask_enabled(pio0, 1 << smCmdReader | 1 << smDatReader | 1 << smDatWriter, false);
	pio_restart_sm_mask(pio0, 1 << smCmdReader | 1 << smDatReader | 1 << smDatWriter);
	if (f_fast_on) {	/* WZE 0.4: back to the normal bus timing after a quick file read */
		pio_sm_set_clkdiv_int_frac(pio0, smCmdReader, SLOW_CLKDIV, 0);
		pio_sm_set_clkdiv_int_frac(pio0, smDatReader, SLOW_CLKDIV, 0);
		pio_sm_set_clkdiv_int_frac(pio0, smDatWriter, SLOW_CLKDIV, 0);
		f_fast_on = false;
	}
	pio_sm_exec(pio0, smCmdReader, pio_encode_jmp(offsetCmdReader));	// restart smCmdReader PC
	pio_sm_exec(pio0, smDatReader, pio_encode_jmp(offsetDatReader));	// restart smDatReader PC
	pio_sm_exec(pio0, smDatWriter, pio_encode_jmp(offsetDatWriter));	// restart smDatWriter PC
	pio_sm_clear_fifos(pio0, smCmdReader);
	pio_sm_clear_fifos(pio0, smDatReader);
	pio_sm_drain_tx_fifo(pio0, smDatWriter); // drain instead of clear, so that we empty the OSR

	// Reset mc state machine
	current_state = MC_IDLE;
	next_state = MC_IDLE;
	command_state = MC_IDLE;
	sm_byte_counter = 0;
	sm_address = 0x0000;
	checksum = 0x00;
	recv_checksum = 0x00;
	sw_status = 0x0000;

	pio_enable_sm_mask_in_sync(pio0, 1 << smCmdReader | 1 << smDatReader | 1 << smDatWriter);
	pio_interrupt_clear(pio0, 0);
	last_sel_ms = to_ms_since_boot(get_absolute_time());
}

void __not_in_flash_func(cancel_ack)() {
	pio_sm_exec(pio0, smCmdReader, pio_encode_jmp(offsetCmdReader));		// restart smCmdReader
}

bool should_sync() {
	if(current_state == MC_IDLE) {
		if(mc.out_of_sync) {
			if((to_ms_since_boot(get_absolute_time()) - mc.last_operation_timestamp) > IDLE_AUTOSYNC_TIMEOUT)
				return true;
		}
	}
	return false;
}

void __not_in_flash_func(state_machine_tick)(uint8_t data) {
	bool valid_command = false;
	current_state = next_state;

	switch(current_state) {
		case MC_IDLE: // idle / sleeping
			next_state = MC_IDLE;
			command_state = MC_IDLE;
			sm_byte_counter = 0;
			sm_address = 0x0000;
			checksum = 0x00;
			recv_checksum = 0x00;
			sw_status = 0x0000;
			switch(data) {
				case MEMCARD_TOP:
					// Send flag byte and start transaction
					write_byte_blocking(pio0, smDatWriter, mc.flag_byte);
					next_state = MC_COMMAND;
					break;
				case PAD_TOP:
					if (hf_armed) {
						/* answer as a digital pad: ID 0x41 goes out with the next byte, keep the ACK */
						hf_next_buttons();
						pe_data[0] = hf_buttons & 0xFF; pe_data[1] = hf_buttons >> 8; pe_len = 2;
						write_byte_blocking(pio0, smDatWriter, 0x41);
						next_state = PE_ID;
						break;
					}
					if (MIDI_ENABLED) {
						/* WZE Link 0.2: MIDI device on controller 1, up to 2 events per poll */
						for (int i = 0; i < 6; i++) pe_data[i] = 0;
						if (midi_in_pop(&pe_data[0])) midi_in_pop(&pe_data[3]);
						pe_len = 6;
						write_byte_blocking(pio0, smDatWriter, MIDI_PAD_ID);
						next_state = PE_ID;
						break;
					}
					next_state = PAD_ACCESS;
					// fall through and cancel ack
				default:
					cancel_ack();
			}
			break;
		case PE_ID:		/* host sent 0x42 (read buttons): reply 0x5A next */
			if (data == PAD_READ) {
				write_byte_blocking(pio0, smDatWriter, 0x5A);
				pe_k = 0;
				next_state = PE_DATA;
			} else {			/* config/other commands: step aside */
				cancel_ack();
				next_state = MC_IDLE;
			}
			break;
		case PE_DATA:
			write_byte_blocking(pio0, smDatWriter, pe_data[pe_k++]);
			if (pe_k >= pe_len) next_state = PE_END;
			break;
		case PE_END:	/* last byte of a pad read: no ACK */
			cancel_ack();
			next_state = MC_IDLE;
			break;
		case PAD_ACCESS:	/* during PAD interactiona always cancel ACKs to avoid interfering */
			cancel_ack();
			
			switch(data) {
				case PAD_READ:
					next_state = PAD_SNIFF;
					break;
				default:
					next_state = MC_IDLE;
			}
			
			break;
		case PAD_SNIFF:
			cancel_ack();
			switch (sm_byte_counter) {
				case 0:
					pio_sm_clear_fifos(pio0, smDatReader);	// clear out Hi-Z, idlo, and idhi bytes
					break;
				case 1: 
					sw_status = read_byte_blocking(pio0, smDatReader);
					break;
				case 2:
					sw_status = sw_status | (read_byte_blocking(pio0, smDatReader) << 8);
					if(sw_status == (START & SELECT & TRIANGLE))	// perform manual sync
						if(mc.out_of_sync)
							memory_card_sync(&mc);
					break;
				default:
					next_state = MC_IDLE;
			}
			++sm_byte_counter;
			break;
		case MC_COMMAND: // received a wake up byte, wait for command
			switch(data) {
				case MEMCARD_READ:
					valid_command = true;
					command_state = MC_EXECUTE_READ;
					break;
				case MEMCARD_WRITE:
					valid_command = true;
					command_state = MC_EXECUTE_WRITE;
					break;
				case MEMCARD_ID:
					valid_command = true;
					command_state = MC_EXECUTE_ID;
					break;
				case MSG_CMD:
					m_i = 0;
					write_byte_blocking(pio0, smDatWriter, MC_ID1);
					next_state = M_HDR;
					break;
				case FILE_CMD_SLOW:
				case FILE_CMD_FAST:
				case FILE_CMD_VFAST:
					f_cmd = data; f_j = 0;
					hf_armed = false;	/* the WZE loader is running: no hands-free presses */
					write_byte_blocking(pio0, smDatWriter, MC_ID1);
					next_state = F_HDR;
					break;
				default:
					valid_command = false;
					next_state = MC_IDLE;
			}
			if (valid_command) {
				valid_command = false;
				next_state = MC_SEND_ID;
				write_byte_blocking(pio0, smDatWriter, MC_ID1);
			}
			break;
		case MC_SEND_ID:
			if (command_state == MC_EXECUTE_ID) {
				// ID doesn't need to receive an address
				next_state = command_state;
			} else {
				next_state = MC_RECV_ADDR;
			}
			write_byte_blocking(pio0, smDatWriter, MC_ID2);
			break;
		case MC_RECV_ADDR: // receive the address
			if (sm_byte_counter == 0) {
				// Filler
				write_byte_blocking(pio0, smDatWriter, 0x00);
				sm_byte_counter++;
			} else if (sm_byte_counter == 1) {
				// MSB
				sm_address = data << 8;
				// Send MSB
				write_byte_blocking(pio0, smDatWriter, data);
				sm_byte_counter++;
			} else if (sm_byte_counter == 2) {
				// LSB
				sm_address |= data;
				if (hf_armed && command_state == MC_EXECUTE_READ && sm_address >= 1 && sm_address <= 15 && hf_polls > HF_START_POLLS)
					hf_armed = false;	// WZE: Memory Card screen is reading the directory, stop pressing
				if(command_state == MC_EXECUTE_READ) {
					write_byte_blocking(pio0, smDatWriter, MC_ACK1);
				} else {
					// Otherwise send LSB
					write_byte_blocking(pio0, smDatWriter, data);
				}

				next_state = command_state;
				command_state = MC_IDLE;
				sm_byte_counter = 0;
			}
			break;
		case MC_EXECUTE_ID: // send mc id - used to identify which type of device this is
			if(sm_byte_counter < sizeof(id_data)) {
				write_byte_blocking(pio0, smDatWriter, id_data[sm_byte_counter++]);
			} else {
				next_state = MC_IDLE;
			}
			break;
		case MC_EXECUTE_READ: // do a read operation
			if(sm_byte_counter == 0) {
				// Send ACK2
				write_byte_blocking(pio0, smDatWriter, MC_ACK2);
				checksum = ((sm_address & 0xFF00) >> 8) ^ (sm_address & 0x00FF);
			} else if (sm_byte_counter > 0 && sm_byte_counter < 3) {
				if(memory_card_is_sector_valid(&mc, sm_address)) {
					if (sm_byte_counter == 1) {
						// MSB
						write_byte_blocking(pio0, smDatWriter, (sm_address & 0xFF00) >> 8);
					} else {
						// LSB
						write_byte_blocking(pio0, smDatWriter, (sm_address & 0x00FF));
					}
				} else {
					// Abort transaction - invalid sector
					write_byte_blocking(pio0, smDatWriter, 0xff);
					next_state = MC_ABORT;
				}
			} else {
				// Performing read
				// byte counter is 3 at start here
				uint8_t* sec_ptr = memory_card_get_sector_ptr(&mc, sm_address);
				if ((sm_byte_counter - 3) < MC_SEC_SIZE) {
					write_byte_blocking(pio0, smDatWriter, sec_ptr[sm_byte_counter - 3]);
					checksum ^= sec_ptr[sm_byte_counter - 3];
				} else {
					// Send checksum
					write_byte_blocking(pio0, smDatWriter, checksum);
					checksum = 0x00;
					next_state = MC_END;
				}
			}
			sm_byte_counter++;
			break;
		case MC_EXECUTE_WRITE: // do a write operation
			if(memory_card_is_sector_valid(&mc, sm_address)) {
				uint8_t* sec_ptr = memory_card_get_sector_ptr(&mc, sm_address);
				if(sm_byte_counter == 0) {
					checksum = ((sm_address & 0xFF00) >> 8) ^ (sm_address & 0x00FF);
				}
				if(sm_byte_counter < MC_SEC_SIZE) {
					checksum ^= data;
					sec_ptr[sm_byte_counter] = data;
					write_byte_blocking(pio0, smDatWriter, data);
				} else {
					if (sm_byte_counter == MC_SEC_SIZE) {
						// Read checksum
						recv_checksum = data;
						write_byte_blocking(pio0, smDatWriter, MC_ACK1);
					} else {
						// ACK 2
						write_byte_blocking(pio0, smDatWriter, MC_ACK2);
						memory_card_reset_seen_flag(&mc);
						if(sm_address != MC_TEST_SEC) {
							memory_card_set_sync(&mc, true);
						}
						next_state = MC_END;
					}
				}
			} else {
				write_byte_blocking(pio0, smDatWriter, 0xff);
				next_state = MC_ABORT;
			}
			sm_byte_counter++;
			break;
		case F_HDR:		/* f_j: 0 = filler, 1 = BH, 2 = BL */
			if (f_j == 0) {
				write_byte_blocking(pio0, smDatWriter, MC_ID2);
				f_j = 1;
			} else if (f_j == 1) {
				f_bh = data;
				write_byte_blocking(pio0, smDatWriter, 0x00);
				f_j = 2;
			} else {
				/* No copying here: the ACK for this byte comes ~12 us after it, and a 256-byte
				   copy from flash plus a checksum loop probably took longer than that (0.4-test, 14 Dec:
				   first PSone test: no valid reply). Bytes are now read
				   one by one from flash as they go out, and the checksum is built on the way. */
				uint32_t blk = ((uint32_t) f_bh << 8) | data;
				if (blk < FILE_AREA_BLOCKS) { f_ptr = FILE_AREA_PTR + blk * 256; f_end = 'G'; }
				else { f_ptr = f_zero; f_end = 'N'; }
				uint8_t b0 = f_ptr[0];
				write_byte_blocking(pio0, smDatWriter, b0);
				f_chk = f_bh ^ data ^ b0;
				if (f_cmd != FILE_CMD_SLOW) {
					uint16_t div = f_cmd == FILE_CMD_VFAST ? VFAST_CLKDIV : FAST_CLKDIV;
					f_fast_on = true;
					pio_sm_set_clkdiv_int_frac(pio0, smCmdReader, div, 0);
					pio_sm_set_clkdiv_int_frac(pio0, smDatReader, div, 0);
					pio_sm_set_clkdiv_int_frac(pio0, smDatWriter, div, 0);
				}
				f_j = 1;
				next_state = F_DATA;
			}
			break;
		case F_DATA:	/* f_j = index of the byte to send next */
			if (f_j < 256) { uint8_t b = f_ptr[f_j]; write_byte_blocking(pio0, smDatWriter, b); f_chk ^= b; }
			else if (f_j == 256) write_byte_blocking(pio0, smDatWriter, f_chk);
			else { write_byte_blocking(pio0, smDatWriter, f_end); next_state = F_END; }
			f_j++;
			break;
		case M_HDR:		/* m_i: 0 = filler, 1 = LEN */
			if (m_i == 0) { write_byte_blocking(pio0, smDatWriter, MC_ID2); m_i = 1; }
			else {
				m_len = data; m_chk = data; m_i = 0;
				write_byte_blocking(pio0, smDatWriter, 0x00);
				next_state = M_DATA;
			}
			break;
		case M_DATA:
			if (m_i < m_len) {
				if (m_i < MSG_MAX) m_buf[m_i] = data;
				m_chk ^= data; m_i++;
				write_byte_blocking(pio0, smDatWriter, 0x00);
			} else {				/* this is the checksum byte */
				m_ok = data == m_chk && m_len <= MSG_MAX;
				write_byte_blocking(pio0, smDatWriter, m_ok ? 'G' : 'N');
				next_state = M_END;
			}
			break;
		case M_END:		/* last byte: no ACK */
			cancel_ack();
			if (m_ok && !wze_msg_ready) {
				for (int i = 0; i < m_len; i++) wze_msg[i] = m_buf[i] & 0x7F;
				wze_msg_len = m_len;
				wze_msg_ready = true;
			}
			hf_armed = false;		/* the Groovebox is running */
			next_state = MC_IDLE;
			break;
		case F_END:		/* last byte: no ACK */
			cancel_ack();
			next_state = MC_IDLE;
			break;
		case MC_ABORT: // something went wrong, abort
			write_byte_blocking(pio0, smDatWriter, 0xff);
			next_state = MC_IDLE;
			break;
		case MC_END: // end
			// Send end byte and update timestamp
			if(recv_checksum == checksum) {
				write_byte_blocking(pio0, smDatWriter, MC_GOOD);
			} else {
				write_byte_blocking(pio0, smDatWriter, MC_BAD_CHK);
			}
			memory_card_update_timestamp(&mc);
			next_state = MC_IDLE;
			break;
		default:
			next_state = MC_IDLE;
			write_byte_blocking(pio0, smDatWriter, 0xff);
	}
}

_Noreturn void __not_in_flash_func(simulation_thread)() {
	while(true) {
		uint8_t item = read_byte_blocking(pio0, smCmdReader);
		state_machine_tick(item);
		if(should_sync()) {
			memory_card_sync(&mc);
		}
	}
}

_Noreturn int simulate_memory_card() {
	uint32_t status;
	status = memory_card_init(&mc);
	if(status != MC_OK) {
		while(true) {
			led_blink_error(status);
			sleep_ms(2000);
		}
	}
	status = memory_card_import(&mc, MEMCARD_FILE_NAME);
	if(status != MC_OK) {
		while(true) {
			led_blink_error(status);
			sleep_ms(2000);
		}
	}

	printf("\n\nInitializing memory card simulation...\n");

	/* Setup PIO interrupts */
	irq_set_exclusive_handler(PIO0_IRQ_0, pio0_irq0); // installed on the current core (0)
	irq_set_enabled(PIO0_IRQ_0, true);

	offsetSelMonitor = pio_add_program(pio0, &sel_monitor_program);
	offsetCmdReader = pio_add_program(pio0, &cmd_reader_program);
	offsetDatReader = pio_add_program(pio0, &dat_reader_program);
	offsetDatWriter = pio_add_program(pio0, &dat_writer_program);

	smSelMonitor = pio_claim_unused_sm(pio0, true);
	smCmdReader = pio_claim_unused_sm(pio0, true);
	smDatReader = pio_claim_unused_sm(pio0, true);
	smDatWriter = pio_claim_unused_sm(pio0, true);

	dat_writer_program_init(pio0, smDatWriter, offsetDatWriter, PIN_DAT, PIN_SEL);
	cmd_reader_program_init(pio0, smCmdReader, offsetCmdReader, PIN_CMD, PIN_ACK);
	dat_reader_program_init(pio0, smDatReader, offsetDatReader, PIN_DAT);
	sel_monitor_program_init(pio0, smSelMonitor, offsetSelMonitor, PIN_SEL);


	/* Enable all SM simultaneously */
	uint32_t smMask = (1 << smSelMonitor) | (1 << smCmdReader) | (1 << smDatReader) | (1 << smDatWriter);
	pio_enable_sm_mask_in_sync(pio0, smMask);

	/* Launch memory card thread */
	printf("\n\nStarting simulation core...\n");
	multicore_launch_core1(simulation_thread);
	multicore_lockout_victim_init();	// prepare core0 to be locked by core1 (when writing flash)

	/* core 0: interrupts (SEL high, MIDI in), plus WZE hands-free re-arm and LED */
	if (MIDI_ENABLED) { midi_in_init(); usb_midi_host_init(); }
	bool shown_armed = !hf_armed;
	uint32_t midi_seen = 0, midi_led_until = 0;
	while(true) {
		uint32_t now = to_ms_since_boot(get_absolute_time());
		if (!hf_armed && HF_ENABLED && last_sel_ms && (now - last_sel_ms) > HF_REARM_MS) {
			hf_polls = 0;			// console switched off: next boot is hands-free again
			hf_armed = true;
		}
		if (hf_armed != shown_armed) {
			shown_armed = hf_armed;
			led_hands_free(hf_armed);
		}
		/* MIDI activity: a short purple flash */
		uint32_t n = MIDI_ENABLED ? midi_in_count() : 0;
		if (n != midi_seen) { midi_seen = n; led_midi(true); midi_led_until = now + 60; }
		else if (midi_led_until && now > midi_led_until) { midi_led_until = 0; led_midi(false); led_hands_free(hf_armed); }
		/* 0.5.2: USB diagnosis colour for 2 s (white device, cyan MIDI, red unplugged) */
		if (MIDI_ENABLED) {
			uint8_t ev = usb_midi_host_event();
			if (ev) { led_usb(ev); midi_led_until = now + 2000; }
		}
		/* the USB host needs frequent attention: no long sleeps on core 0 any more */
		if (MIDI_ENABLED) {
			uint32_t t_end = now + 10;
			while (to_ms_since_boot(get_absolute_time()) < t_end) {
				usb_midi_host_task();
				if (wze_msg_ready) {			/* 0.5: a message from the PS1 for the keyboard */
					usb_midi_host_send_msg(wze_msg, wze_msg_len);
					wze_msg_count++;
					wze_msg_ready = false;
				}
			}
		} else sleep_ms(10);
	}
}