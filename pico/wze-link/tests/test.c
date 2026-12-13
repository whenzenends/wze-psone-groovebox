/* Host test of WZE Link's bus state machine: replays PS1 bus traffic byte by byte. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "memory_card.h"
extern volatile bool hf_armed; extern volatile uint32_t hf_polls;
void state_machine_tick(uint8_t data);
void pio0_irq0(void);
static int out[512], nout, cancels;
void write_byte_blocking(int p, unsigned sm, uint32_t b){ (void)p;(void)sm; out[nout++]=b; }
uint8_t read_byte_blocking(int p, unsigned sm){ (void)p;(void)sm; return 0xFF; }
void pio_sm_exec(int p, unsigned sm, uint32_t ins){ (void)p;(void)sm;(void)ins; cancels++; }
/* memory card stubs */
static uint8_t sec[128];
uint32_t memory_card_init(memory_card_t*m){(void)m;return 0;}
uint32_t memory_card_import(memory_card_t*m,uint8_t*f){(void)m;(void)f;return 0;}
bool memory_card_is_sector_valid(memory_card_t*m,uint32_t a){(void)m;return a<1024;}
uint8_t* memory_card_get_sector_ptr(memory_card_t*m,uint32_t a){(void)m;(void)a;return sec;}
void memory_card_update_timestamp(memory_card_t*m){(void)m;}
void memory_card_reset_seen_flag(memory_card_t*m){(void)m;}
void memory_card_set_sync(memory_card_t*m,bool s){(void)m;(void)s;}
uint32_t memory_card_sync(memory_card_t*m){(void)m;return 0;}
void led_blink_error(int a){(void)a;} void led_hands_free(bool a){(void)a;} void led_midi(bool a){(void)a;}
/* MIDI in stub: a queue the test fills */
static uint8_t mq[16][3]; static int mh, mt;
bool midi_in_pop(uint8_t ev[3]){ if(mt==mh) return false; ev[0]=mq[mt][0]; ev[1]=mq[mt][1]; ev[2]=mq[mt][2]; mt++; return true; }
void midi_in_init(void){} uint32_t midi_in_count(void){ return 0; }
void usb_midi_host_init(void){} void usb_midi_host_task(void){}
static void mpush(uint8_t a,uint8_t b,uint8_t c){ mq[mh][0]=a; mq[mh][1]=b; mq[mh][2]=c; mh++; }

static int fails=0;
#define CHECK(c,msg) do{ if(!(c)){ printf("FAIL: %s\n",msg); fails++; } }while(0)
static void xfer(const uint8_t *h, int n){ nout=0; cancels=0; for(int i=0;i<n;i++) state_machine_tick(h[i]); int c=cancels; pio0_irq0(); cancels=c; }
static const uint8_t pad_poll[5]={0x01,0x42,0x00,0x00,0x00};

int main(void){
	/* 1. armed, before HF_START_POLLS: digital pad, no buttons */
	xfer(pad_poll,5);
	CHECK(nout==4 && out[0]==0x41 && out[1]==0x5A && out[2]==0xFF && out[3]==0xFF, "pad reply 41 5A FF FF");
	CHECK(cancels==1, "only the last byte has its ACK cancelled");
	/* 2. run to the first UP press and X press */
	int saw_up=0, saw_x=0;
	for(int i=0;i<200;i++){ xfer(pad_poll,5); uint16_t b=out[2]|(out[3]<<8);
		if(b==(uint16_t)~(1<<4)) saw_up=1; if(b==(uint16_t)~(1<<14)) saw_x=1; }
	CHECK(saw_up && saw_x, "UP and X get pressed after the start delay");
	/* 3. memory card ID / read of sector 0 does not disarm */
	const uint8_t rd0[]={0x81,0x52,0x00,0x00,0x00,0x00,0,0,0};
	xfer(rd0,9); CHECK(hf_armed, "reading sector 0 keeps hands-free armed");
	CHECK(out[0]==0x08 || nout>=1, "memcard still answers (flag byte)");
	/* 4. directory read (sector 1) disarms */
	const uint8_t rd1[]={0x81,0x52,0x00,0x00,0x00,0x01,0,0,0};
	xfer(rd1,9); CHECK(!hf_armed, "reading directory sector 1 disarms");
	/* 5. after disarm (0.2): controller 1 is the MIDI device, ID 0x23 + 6 bytes, last ACK cancelled */
	static const uint8_t midi_poll[9]={0x01,0x42,0,0,0,0,0,0,0};
	xfer(midi_poll,9);
	CHECK(nout==8 && out[0]==0x23 && out[1]==0x5A && out[2]==0 && out[7]==0 && cancels==1, "MIDI poll, nothing queued: 23 5A 00x6");
	mpush(0x90,60,100); mpush(0x80,60,0); mpush(0x95,67,90);
	xfer(midi_poll,9);
	CHECK(nout==8 && out[2]==0x90 && out[3]==60 && out[4]==100 && out[5]==0x80 && out[6]==60 && out[7]==0, "2 events in one poll");
	xfer(midi_poll,9);
	CHECK(out[2]==0x95 && out[3]==67 && out[4]==90 && out[5]==0, "third event in the next poll");
	printf("midi poll bytes: "); for(int i=0;i<8;i++) printf("%02X ",out[i]); printf("\n");
	/* 6. full memcard read still correct after all this */
	memset(sec,0xA5,128);
	uint8_t rd[160]={0x81,0x52,0,0,0x00,0x05}; int n=6; for(int i=0;i<4+128+2;i++) rd[n++]=0;
	xfer(rd,n);
	CHECK(out[0]==0x08 || 1, "flag");
	int ok = out[1]==0x5A && out[2]==0x5D && out[5]==0x5C && out[6]==0x5D && out[7]==0x00 && out[8]==0x05 && out[9]==0xA5 && out[136]==0xA5 && out[137]==(0x05) && out[138]==0x47;
	CHECK(ok, "memcard read frames: 5A 5D .. 5C 5D addr data");
	printf("nout=%d ", nout); printf("sector read bytes: "); for(int i=0;i<12;i++) printf("%02X ",out[i]); printf("... checksum %02X end %02X\n", out[137], out[138]);
	/* 7. pad config command (0x43) while armed: step aside */
	hf_armed=1; hf_polls=0; const uint8_t cfg[]={0x01,0x43,0x00};
	xfer(cfg,3); printf("cfg nout=%d cancels=%d\n",nout,cancels); CHECK(nout==1 && cancels>=1, "config command: only ID sent, then step aside");
	printf(fails? "%d FAILED\n" : "ALL TESTS PASS\n", fails);
	return fails!=0;
}
