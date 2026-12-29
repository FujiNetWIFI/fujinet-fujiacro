/*
 * adam.h -- the Coleco Adam: what its own files share.
 */
#ifndef ADAM_H
#define ADAM_H

#include <stdint.h>

/* tms.asm: the VDP and its frame interrupt */
extern volatile uint8_t vdp_busy, vdp_pend;
void vdp_catch_up(void);
extern uint8_t nmi_pal;         /* a 50 Hz machine: every fifth frame counts twice */
void tms_init(void);
void tms_on(void);
void tms_quiet(void);           /* the screen and its interrupt off */
extern const uint16_t *rs_want;
extern uint16_t *rs_shown;
extern uint8_t rs_row;
void row_show(void);            /* what rs_want has and rs_shown not, on row rs_row */

/* scr.c */
void scr_flush(void);           /* the rows that changed (once a pass) */

/* eoscall.asm */
extern uint8_t joy_ctl[4];      /* controller 1: stick, left fire, right fire, keypad code */
void eos_kbd_start(void);       /* ask the keyboard for a character */
uint8_t eos_kbd_end(void);      /* 0 none yet, 1 failed (ask again), else the character */
void joy_read(void);            /* controller 1 into joy_ctl, read from its port */

/* snd.asm */
extern uint8_t sn_id;
void sn_go(void);

uint8_t plat_net_probe(void);

#endif
