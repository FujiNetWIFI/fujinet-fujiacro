/*
 * scr.c -- the text screen (scr.h) on the Adam: 32x24, any cell in any two
 * of the TMS9918A's colors. Everything is written to a copy in memory, and
 * once a pass the cells that changed go to the VDP: a row made again never
 * blinks, and several rows of chat move up as one.
 */
#include <string.h>
#include "scr.h"
#include "adam.h"
#include "sound.h"

enum { BLACK = 1, MGREEN, LGREEN, DBLUE, LBLUE, DRED, CYAN, MRED, LRED, DYELLOW, LYELLOW, DGREEN, MAGENTA, GRAY, WHITE };
#define ON(ink, paper) ((ink) << 4 | (paper))

static const uint8_t look[N_PALS] = {
    ON(WHITE, BLACK), ON(CYAN, BLACK), ON(LGREEN, BLACK), ON(LYELLOW, BLACK),   /* CHAT SYSTEM NOTE DEAL */
    ON(LYELLOW, BLACK), ON(WHITE, BLACK), ON(WHITE, BLACK),                     /* ENTRY WIN RESULT */
    ON(WHITE, DBLUE), ON(WHITE, BLACK), ON(WHITE, BLACK),                       /* HEAD SCORE INPUT */
    ON(WHITE, DBLUE), ON(BLACK, GRAY),                                          /* TITLE HILITE */
};
static const uint8_t seat_ink[5] = { CYAN << 4, MAGENTA << 4, LYELLOW << 4, LGREEN << 4, LRED << 4 };

uint16_t scr_shown[SCR_ROWS][SCR_COLS];         /* (the rigs read it) */
static uint16_t want[SCR_ROWS][SCR_COLS];
static uint8_t attr[SCR_ROWS], dirty[SCR_ROWS];
static uint16_t made[SCR_COLS];         /* the row between scr_open and scr_close */
static uint8_t open_row = 0xFF, open_attr;

void scr_init(void)
{
    tms_init();                         /* (all of it 0: nothing, black on black) */
    memset(scr_shown, 0, sizeof(scr_shown));
    scr_begin();
}

void scr_begin(void)
{
    uint8_t i;
    for (i = 0; i < SCR_ROWS; ++i)
        scr_row(i, PAL_CHAT);
}

void scr_open(uint8_t row, uint8_t p)
{
    open_row = row;
    open_attr = look[p];
    made[0] = ' ' | (uint16_t)open_attr << 8;
    memcpy(made + 1, made, sizeof(made) - 2);   /* (forwards: the first, all along) */
}

void scr_close(void)
{
    attr[open_row] = open_attr;
    memcpy(want[open_row], made, sizeof(made));
    dirty[open_row] = 1;
    open_row = 0xFF;
}

void scr_row(uint8_t row, uint8_t p)
{
    scr_open(row, p);
    scr_close();
}

static uint8_t inked(uint8_t a, uint8_t ink)
{
    uint8_t paper = a & 15;
    switch (ink) {
    case INK_TEXT:   return a;
    case INK_LETTER: return paper | LYELLOW << 4;
    case INK_LIT:    return paper | LGREEN << 4;
    case INK_LATE:   return ON(WHITE, DRED);
    case INK_NUMBER:
    case INK_ME:     return paper | WHITE << 4;
    case INK_HINT:   return paper | CYAN << 4;
    }
    ink -= INK_SEAT;
    if (ink >= 5)
        ink -= 5;
    return paper | seat_ink[ink];
}

void scr_put(uint8_t row, uint8_t col, uint8_t ink, const char *s, uint8_t n)
{
    uint8_t made_now = row == open_row, a;
    uint8_t *p;
    if (col >= SCR_COLS)
        return;
    if (n > SCR_COLS - col)
        n = SCR_COLS - col;
    p = (uint8_t *)((made_now ? made : want[row]) + col);
    a = inked(made_now ? open_attr : attr[row], ink);
    while (n) {
        *p = *s;
        ++p;
        *p = a;
        ++p;
        ++s;
        --n;
    }
    if (!made_now)
        dirty[row] = 1;
}

void scr_up(uint8_t row, uint8_t n)
{
    --n;
    memcpy(want[row], want[row + 1], (uint16_t)n * (SCR_COLS * 2));
    memcpy(attr + row, attr + row + 1, n);
    memset(dirty + row, 1, n);
}

void scr_show(void)
{
    scr_flush();
    tms_on();
}

void scr_flush(void)
{
    uint8_t i;
    for (i = 0; i < SCR_ROWS; ++i)
        if (dirty[i]) {
            dirty[i] = 0;
            rs_want = want[i];
            rs_shown = scr_shown[i];
            rs_row = i;
            row_show();
        }
}

void snd_cue(uint8_t id)
{
    sn_id = id;
    sn_go();
}
