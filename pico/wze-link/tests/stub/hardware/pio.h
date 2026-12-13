#pragma once
#include "pico/stdlib.h"
typedef int PIO; enum { pio0 = 0 }; enum { pis_interrupt0 = 0, PIO0_IRQ_0 = 0 };
void pio_sm_exec(PIO p, uint sm, uint32_t ins);
static inline uint32_t pio_encode_jmp(uint a){ return a; }
#define pio_set_sm_mask_enabled(...) (void)0
#define pio_restart_sm_mask(...) (void)0
#define pio_sm_clear_fifos(...) (void)0
#define pio_sm_drain_tx_fifo(...) (void)0
#define pio_enable_sm_mask_in_sync(...) (void)0
#define pio_interrupt_clear(...) (void)0
#define irq_set_exclusive_handler(...) (void)0
#define irq_set_enabled(...) (void)0
#define pio_add_program(...) 0
#define pio_claim_unused_sm(...) 0
#define multicore_launch_core1(...) (void)0
#define multicore_lockout_victim_init() (void)0
