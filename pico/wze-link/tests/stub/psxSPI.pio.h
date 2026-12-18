#pragma once
#include "hardware/pio.h"
void write_byte_blocking(PIO pio, uint sm, uint32_t byte);
uint8_t read_byte_blocking(PIO pio, uint sm);
#define sel_monitor_program 0
#define cmd_reader_program 0
#define dat_reader_program 0
#define dat_writer_program 0
#define dat_writer_program_init(...) (void)0
#define cmd_reader_program_init(...) (void)0
#define dat_reader_program_init(...) (void)0
#define sel_monitor_program_init(...) (void)0
#define SLOW_CLKDIV 50
extern int clkdiv_now;
static inline void pio_sm_set_clkdiv_int_frac(PIO p, uint sm, uint16_t d, uint8_t f){ (void)p;(void)sm;(void)f; clkdiv_now=d; }
extern uint8_t test_area[];
