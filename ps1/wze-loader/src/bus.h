/* WZE loader: WZE Link 0.4 file reads over the memory-card bus.
 *   host: 81 cmd 00 BH BL 00*256 00 00     cmd 'F' normal / 'Q' quick / 'V' very quick ACK
 *   card: -- flag 5A 5D 00 data*256 chk end chk = BH^BL^data, end 'G' (or 'N': no such block)
 * Polled; interrupts can stay on, as long as nothing else uses the bus (BIOS pad and card
 * drivers stopped). */
#pragma once
#include <stdint.h>

enum { BUS_OK = 0, BUS_NOACK, BUS_HDR, BUS_DATA, BUS_CHK, BUS_END };
extern const char *const BUS_ERR_NAME[];

#define BAUD_250K 0x88
#define BAUD_500K 0x44

void bus_init(void);
int  bus_read_block(uint8_t cmd, uint16_t baud, uint16_t blk, uint8_t *dst);   /* 0 = ok */
void bus_probe_print(void);   /* FntPrint two lines of raw replies (normal card read + file read) */
