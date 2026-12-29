/* scr.h -- a screen of text. A row has a kind (PAL_*), and each run of
 * letters written in it an ink (INK_*, or INK_SEAT + a seat): a machine
 * shows what it can of the two. */
#ifndef SCR_H
#define SCR_H

#include <stdint.h>

#if defined(_CMOC_VERSION_) && !defined(COCO3)
#define SCR_COLS   32           /* a CoCo 1/2 */
#define CHAT_KEEP  60           /* (its memory is what 32K leaves) */
#elif defined(PLAT_IS_ADAM) || defined(PLAT_IS_ZX)
#define SCR_COLS   32
#elif defined(__MSDOS__)
#define SCR_COLS   80
#define SCR_ROWS   25
#define SIDE       18           /* columns of a panel at the right, with the scores */
#define SCORE_ROWS 0
#elif defined(__H89__)
#define SCR_COLS   80
#define SCR_ROWS   25           /* (one types on the H19's 25th line, which stays as the others go up) */
#define SCORE_ROWS 1
#else
#define SCR_COLS   40
#endif
#ifndef SCR_ROWS
#define SCR_ROWS   24
#endif
#ifndef SIDE
#define SIDE       0
#endif
#ifndef SCORE_ROWS
#define SCORE_ROWS 2            /* rows of scores under the letters */
#endif
#ifndef CHAT_KEEP
#define CHAT_KEEP  120          /* rows of chat kept to look back at */
#endif
#define CHAT_HIST  60           /* ...and asked for on joining */
#define CHAT_COLS  (SCR_COLS - SIDE)
#define CHAT_TOP   (1 + SCORE_ROWS)
#define CHAT_ROWS  (SCR_ROWS - 2 - SCORE_ROWS)
#define INPUT_ROW  (SCR_ROWS - 1)

enum {
    PAL_CHAT, PAL_SYSTEM, PAL_NOTE, PAL_DEAL, PAL_ENTRY, PAL_WIN, PAL_RESULT,   /* proto.h's ST_*, in its order */
    PAL_HEAD, PAL_SCORE, PAL_INPUT, PAL_TITLE, PAL_HILITE, N_PALS
};
enum {
    INK_TEXT, INK_LETTER, INK_LIT, INK_LATE, INK_NUMBER, INK_ME, INK_HINT, INK_SEAT
};

void scr_init(void);
void scr_begin(void);                           /* clear, all rows PAL_CHAT; off */
void scr_row(uint8_t row, uint8_t pal);         /* a row's kind; it is cleared */
void scr_put(uint8_t row, uint8_t col, uint8_t ink, const char *s, uint8_t n);
/* Between scr_open and scr_close the row is made out of sight, and shown whole:
 * one that is drawn again and again never blinks. (scr_up
 * may come between the two.) */
void scr_open(uint8_t row, uint8_t pal);
void scr_close(void);
void scr_up(uint8_t row, uint8_t n);            /* rows row+1.. move up one, with their kinds */
#ifdef __H89__
void scr_shift(uint8_t row, uint8_t by, uint8_t up);    /* the chat's rows move by some, before they are made again */
#endif
#if SIDE
void scr_panel(uint8_t col);                    /* the chat's rows end at col, a line down it (till scr_begin) */
#endif
void scr_show(void);                            /* on, from the next frame */

#endif
