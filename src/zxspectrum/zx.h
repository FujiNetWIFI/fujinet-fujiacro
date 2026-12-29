/*
 * zx.h -- the ZX Spectrum with the FujiNet card: what its own files share.
 */
#ifndef ZX_H
#define ZX_H

#include <stdint.h>

/* card.asm */
void zx_card(void);
uint8_t zx_model(void);
void zx_reset_config(void);

/* isr.asm: the frame interrupt, fifty a second */
extern volatile uint8_t vbi_count;
void zx_irq(void);

/* input.c, from the interrupt; keys.asm */
void kb_frame(void);
extern uint8_t kb_raw[8];       /* the keyboard's half-rows, a bit set for a key down */
uint8_t kb_read(void);          /* read them; 0: no key is down */

/* scr.c, row.asm */
void scr_flush(void);           /* the rows that changed (once a pass) */
extern const uint16_t *rs_want;
extern uint16_t *rs_shown;
extern uint8_t rs_row;
void row_show(void);            /* what rs_want has and rs_shown not, on row rs_row */

/* nstrans.c */
void nst_idle(void);            /* called while waiting for a frame: the link goes on */

#endif
