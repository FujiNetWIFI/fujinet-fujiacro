/* a2.h -- what the Apple II's assembly gives the C (lowlevel.s, snd.s). */
#ifndef A2_H
#define A2_H

#include <stdint.h>

void __fastcall__ clk_init(uint8_t mode);
void frame_tick(void);                  /* called often: the clock, and the keys */
void jiffy(void);
uint8_t mb_detect(void);
uint8_t vbl_pal(void);
void text_on(void);                     /* the 40x24 text screen */
void __fastcall__ spin(uint8_t n);      /* n times 256 cycles */
extern uint8_t mb_slot, clk_mode;
#pragma zpsym ("mb_slot")
#pragma zpsym ("clk_mode")
extern uint8_t clk_pal, clk_iie;        /* clk_iie: a //e or later (small letters) */
extern uint8_t key_raw[8], key_n;

#endif
