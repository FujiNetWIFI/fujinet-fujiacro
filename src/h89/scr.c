/*
 * scr.c -- the text screen (scr.h) on the H19: 80 columns, 24 rows and the
 * 25th line, where one types. No colors: the head, a title and the chosen
 * row are reverse video, and so are the words of a deal and of the win, a
 * vote's number, the letters answered (in the head: plain) and the clock's
 * last seconds. Every cell written is a cell wanted (h19.c): what differs
 * from what the terminal shows is sent, once a pass.
 */
#include <string.h>
#include "scr.h"
#include "h19.h"

#define BAND_AT 18                      /* a title's and the chosen row's bar: these columns, not all 80 */
#define BAND    44

static uint8_t pals[SCR_ROWS];
static uint8_t made[SCR_COLS];          /* the row between scr_open and scr_close */
static uint8_t open_row = 0xFF, open_pal;

void scr_init(void)
{
}

void scr_begin(void)
{
    memset(pals, PAL_CHAT, sizeof(pals));
    h19_clear();
}

void scr_open(uint8_t row, uint8_t pal)
{
    open_row = row;
    open_pal = pal;
    memset(made, H19_BLANK, SCR_COLS);
    if (pal == PAL_HEAD)
        memset(made, H19_BLANK | H19_REV, SCR_COLS);
    else if (pal == PAL_TITLE || pal == PAL_HILITE)
        memset(made + BAND_AT, H19_BLANK | H19_REV, BAND);
}

void scr_close(void)
{
    pals[open_row] = open_pal;
    if (memcmp(h19_row[open_row], made, SCR_COLS)) {
        memcpy(h19_row[open_row], made, SCR_COLS);
        h19_touch(open_row);
    }
    open_row = 0xFF;
}

void scr_row(uint8_t row, uint8_t pal)
{
    scr_open(row, pal);
    scr_close();
}

void scr_put(uint8_t row, uint8_t col, uint8_t ink, const char *s, uint8_t n)
{
    uint8_t pal, rev = 0, words = 0, chr, *spot;
    if (col >= SCR_COLS)
        return;
    if (n > SCR_COLS - col)
        n = SCR_COLS - col;
    pal = row == open_row ? open_pal : pals[row];
    spot = (row == open_row ? made : h19_row[row]) + col;
    if (pal == PAL_HEAD || pal == PAL_TITLE || pal == PAL_HILITE)
        rev = H19_REV;
    if (ink == INK_LIT || ink == INK_NUMBER || ink == INK_LATE)
        rev ^= H19_REV;
    else if (ink == INK_TEXT && (pal == PAL_DEAL || pal == PAL_WIN))
        words = 1;
    if (!rev && !words)
        memcpy(spot, s, n);
    else
        while (n--) {
            chr = (uint8_t)*s++;
            if (words)
                rev = chr == ' ' ? 0 : H19_REV;
            *spot++ = chr | rev;
        }
    if (row != open_row)
        h19_touch(row);
}

/* (n: always to the 24th row) */
void scr_up(uint8_t row, uint8_t n)
{
    memmove(pals + row, pals + row + 1, n - 1);
    h19_up(row);
}

/* (the rows' kinds and what is new in them: the caller makes them all again) */
void scr_shift(uint8_t row, uint8_t by, uint8_t up)
{
    while (by--)
        if (up)
            h19_up(row);
        else
            h19_down(row);
}

void scr_show(void)
{
}
