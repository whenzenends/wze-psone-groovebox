#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
typedef unsigned int uint;
typedef uint64_t absolute_time_t;
static inline absolute_time_t get_absolute_time(void){ return 0; }
static inline uint32_t to_ms_since_boot(absolute_time_t t){ (void)t; return 1000; }
static inline void sleep_ms(uint32_t m){ (void)m; }
#define __not_in_flash_func(f) f
#define _Noreturn
