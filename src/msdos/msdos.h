/* msdos.h -- what src/msdos's files share. One program, ACRO.EXE, for any
 * PC, PCjr or Tandy 1000: 80 columns of text on whatever is there. */
#ifndef MSDOS_H
#define MSDOS_H

#include <stdint.h>

/* plat.c */
extern uint8_t plat_pcjr;       /* F000:FFFE is FDh */
uint8_t plat_net_probe(void);   /* something answers INT F5h: FUJINET.SYS,
                                 * or the FujiNet card's ROM */

/* scr.c: the screen, drawn once a pass (frame_wait) */
void scr_flush(void);

/* scra.asm: n cells of a row put on the screen, those it does not show
 * already (want, shown: words, a letter and its attribute) */
void __near row_show(const uint16_t *want, uint16_t *shown, uint16_t at, uint16_t n);
#pragma aux row_show "*_" parm [si] [bx] [di] [cx] modify [ax bx cx dx si di es]
extern uint16_t scr_seg;        /* B800, or B000 (mono) */
extern uint8_t scr_snow;        /* a real CGA: write only while its beam is off */
#pragma aux scr_seg "_*"
#pragma aux scr_snow "_*"

/* spk.c */
void snd_tick(void);            /* the jiffies since: the sounds' steps */
void snd_off(void);

/* fbport.c, fbnet.c: the link. Two ways to the FujiNet: FUJINET.SYS's
 * serial port, found and driven by its interrupt (a request is written and
 * its reply gathered on the passes that follow); or, where no UART answers
 * (the FujiNet card's ROM), fujinet-lib's calls through INT F5h, each one
 * waited on. */
void fb_off(void);              /* the serial port given back to FUJINET.SYS */

/* bench.c (the rigs' builds, -DBENCH) */
void bench_screen(void);
uint8_t bench_key(void);

/* lobby.c */
void lobby_return(void);

#endif
