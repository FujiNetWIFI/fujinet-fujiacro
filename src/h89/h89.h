/*
 * h89.h -- the Heathkit H89's console and clock (h89io.asm), its FujiNet
 * card (fbport.c), and what the H89 files share among themselves. From
 * FujiNet Golf's.
 */
#ifndef H89_H
#define H89_H

#include <stdint.h>

/* h89io.asm */
uint8_t con_install(void);
void con_remove(void);
void con_put(uint8_t chr) __z88dk_fastcall;
uint8_t con_free(void);
uint8_t con_flushed(void);
uint8_t con_idle(void);         /* flushed, and the 8250 has sent its last bit */
void con_pump(void);
void con_wait(uint8_t jiffy) __z88dk_fastcall;   /* ...until frame_count's low byte is not `jiffy` */
int kbd_get(void);
uint16_t ticks_now(void);
void os_print(const char *text) __z88dk_fastcall;   /* a '$'-ended string */
void os_exit(void);
extern uint16_t tx_count;       /* bytes sent to the terminal (the rig reads it) */

/* fbport.c: the card's 82C55, polled */
uint8_t fb_ready(void);
uint8_t fb_getc(void);
uint8_t plat_net_probe(void);   /* 1: an 82C55 is there */

/* plat.c */
void snd_toggle_mute(void);
extern uint8_t h89_idle;        /* the screen is all sent */

#endif
