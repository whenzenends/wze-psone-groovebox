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
