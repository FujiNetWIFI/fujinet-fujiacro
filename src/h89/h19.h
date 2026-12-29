/*
 * h19.h -- the H19 terminal's screen (h19.c): 80 columns by 25 rows of
 * characters, written to as cells and sent down the terminal's line only
 * where they differ from what it shows. A cell is a character, 20h-7Eh,
 * and H19_REV when it is in reverse video.
 */
#ifndef H19_H
#define H19_H

#include <stdint.h>

#define H19_COLS  80
#define H19_ROWS  25
#define H19_LAST  24            /* the 25th line: it never scrolls */
#define H19_REV   0x80
#define H19_BLANK ' '

extern uint8_t *h19_row[H19_ROWS];      /* the cells wanted, a row */

void h19_init(void);                    /* the terminal's modes, a blank screen */
void h19_exit(void);                    /* ...as they were */
void h19_touch(uint8_t row);            /* a row was written through h19_row */
void h19_clear(void);                   /* all blank, by ESC E: a new screen */
void h19_up(uint8_t row);               /* the rows under it to the 24th move up one, by the terminal; that one is blank */
void h19_down(uint8_t row);             /* ...from it down (the 24th goes); it is blank */
uint8_t h19_flush(void);                /* send what the line takes till the jiffy ends (three, with much to send); 1: nothing is left */
void h19_repaint(void);                 /* what the terminal shows is not known: all of it again */
void h19_bell(void);

#endif
