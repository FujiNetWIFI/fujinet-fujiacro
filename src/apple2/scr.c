/*
 * scr.c -- the text screen (scr.h) on the Apple II: text page 1, 40x24. No
 * colors: the head is a white bar, and so are the words of a deal, a win and
 * a title; an ink that stands out is the other way from its row. A II or
 * II+ has capitals only.
 */
#include <string.h>
#include "scr.h"
#include "plat.h"
#include "a2.h"

/* the rows' addresses: $0400 + (r & 7) * $80 + (r >> 3) * $28 */
static uint8_t *const rowad[SCR_ROWS] = {
    (uint8_t *)0x400, (uint8_t *)0x480, (uint8_t *)0x500, (uint8_t *)0x580,
    (uint8_t *)0x600, (uint8_t *)0x680, (uint8_t *)0x700, (uint8_t *)0x780,
    (uint8_t *)0x428, (uint8_t *)0x4A8, (uint8_t *)0x528, (uint8_t *)0x5A8,
    (uint8_t *)0x628, (uint8_t *)0x6A8, (uint8_t *)0x728, (uint8_t *)0x7A8,
    (uint8_t *)0x450, (uint8_t *)0x4D0, (uint8_t *)0x550, (uint8_t *)0x5D0,
    (uint8_t *)0x650, (uint8_t *)0x6D0, (uint8_t *)0x750, (uint8_t *)0x7D0,
};

#define BAR   1                 /* the whole row is white */
#define WORDS 2                 /* its words are */
static const uint8_t look[N_PALS] = {
    0, 0, 0, WORDS, 0, WORDS, 0,        /* CHAT SYSTEM NOTE DEAL ENTRY WIN RESULT */
    BAR, 0, 0, BAR, BAR                 /* HEAD SCORE INPUT TITLE HILITE */
};

static uint8_t kind[SCR_ROWS];
static uint8_t made[SCR_COLS], open_row = 0xFF, open_kind;

void scr_init(void)
{
    scr_begin();
    scr_show();
}

void scr_begin(void)
{
    uint8_t r;
    for (r = 0; r < SCR_ROWS; ++r) {
        scr_row(r, PAL_CHAT);
        frame_tick();
    }
}

void scr_row(uint8_t row, uint8_t p)
{
    kind[row] = look[p];
    memset(rowad[row], look[p] == BAR ? 0x20 : 0xA0, SCR_COLS);
}

/* The machine's code of an ASCII character: normal, inverse. (Inverse small
 * letters are the //e's other character set: text_on.) */
void scr_put(uint8_t row, uint8_t col, uint8_t ink, const char *s, uint8_t n)
{
    uint8_t *d = row == open_row ? made : rowad[row];
    uint8_t c, inv = (row == open_row ? open_kind : kind[row]) != 0;
    if (ink == INK_LIT || ink == INK_LATE || ink == INK_NUMBER)
        inv ^= 1;
    n += col;
    if (n > SCR_COLS)
        n = SCR_COLS;
    for (; col < n; ++col) {
        c = *s++;
        if (c >= 0x60 && !clk_iie)
            c = c == 0x60 ? 0x27 : c - 0x20;
        if (!inv)
            c |= 0x80;
        else if (c < 0x60)
            c &= 0x3F;
        d[col] = c;
    }
}

void scr_open(uint8_t row, uint8_t p)
{
    open_kind = look[p];
    memset(made, look[p] == BAR ? 0x20 : 0xA0, SCR_COLS);
    open_row = row;
}

void scr_close(void)
{
    memcpy(rowad[open_row], made, SCR_COLS);
    kind[open_row] = open_kind;
    open_row = 0xFF;
    frame_tick();
}

void scr_up(uint8_t row, uint8_t n)
{
    n += row - 1;
    for (; row < n; ++row) {
        memcpy(rowad[row], rowad[row + 1], SCR_COLS);
        kind[row] = kind[row + 1];
        if (!(row & 7))
            frame_tick();
    }
}

void scr_show(void)
{
    text_on();
}
