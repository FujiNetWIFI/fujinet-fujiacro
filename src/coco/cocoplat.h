/* cocoplat.h -- what the CoCo's modules share: the CoCo 1/2 and, with COCO3,
 * the CoCo 3. (Not "coco.h": CMOC's own <coco.h> would win.)
 *
 * Memory: $0600 DECB's buffer (the link reads into it), $0E90-$0EAD the
 * sound engine's, $1000 the screen ($1000-$27FF; a CoCo 3's -$177F), the
 * program from $2800 (a CoCo 3's from $1800), BASIC's stack under $7F00.
 */
#ifndef COCOPLAT_H
#define COCOPLAT_H

#include <stdint.h>

#define SCREEN ((uint8_t *)0x1000)

/* plat.c */
extern uint8_t kb_rows[8];              /* the keyboard matrix, by column (1 = down) */
extern uint8_t kb_q[8], kb_head, kb_tail;

/* the display (scr2.c, scr3.c) */
void scr_swap(void);                    /* CLEAR on a CoCo 3: RGB <-> composite */

/* the sound (sound.c) */
void snd_tick(void);                    /* once a pass: what the sound does between frames */
void snd_gate(uint8_t on);              /* the DAC and the mux for sound */
void snd_idle(uint8_t seen);            /* wait for the end of jiffy seen, sounding meanwhile */
uint8_t snd_busy(void);                 /* a cue is still sounding */

/* rows.asm */
void row_up(uint8_t *to, uint8_t *from, uint16_t n16);  /* n16 x 16 bytes, going up */
#ifndef COCO3
void row_paint(uint8_t *want, uint8_t *shown, uint8_t *at, uint8_t n);  /* the cells that changed */
#endif

#endif
