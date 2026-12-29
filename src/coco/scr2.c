/*
 * scr2.c -- the text screen (scr.h) on the CoCo 1/2: PMODE 4 (the VDG's
 * RG6, 256x192 in black on white: its border can only be white) at $1000, 32 columns of 8x8 letters: the
 * VDG's own text has no small ones, and 16 rows. No colors: the head is a
 * black bar, and so are the words of a deal, a win and a title; an ink that
 * stands out is the other way from its row. A row is 256 bytes.
 */
#include <string.h>
#include "cocoplat.h"
#include "scr.h"
#include "plat.h"

#define PIA1B  (*(volatile uint8_t *)0xFF22)
#define BAR   1                 /* the whole row is black */
#define WORDS 2                 /* its words are */
#define REV   0x80

static const uint8_t look[N_PALS] = {
    0, 0, 0, WORDS, 0, WORDS, 0,        /* CHAT SYSTEM NOTE DEAL ENTRY WIN RESULT */
    BAR, 0, 0, BAR, BAR                 /* HEAD SCORE INPUT TITLE HILITE */
};

uint8_t cells[SCR_ROWS * SCR_COLS];     /* what the screen shows: ASCII, + REV */
static uint8_t kind[SCR_ROWS];
static uint8_t made[SCR_COLS], open_row = 0xFF, open_kind;

#define CELLS(row) (cells + (uint16_t)(row) * SCR_COLS)
#define AT(row)    (SCREEN + ((uint16_t)(row) << 8))

void scr_init(void)
{
    memset(SCREEN, 0xFF, 6144);
    memset(cells, ' ', sizeof(cells));
    asm {
        sta     $FFC0           ; the SAM: 6K of graphics ...
        sta     $FFC3
        sta     $FFC5
        sta     $FFC6           ; ... at $1000 (8 x 512)
        sta     $FFC8
        sta     $FFCA
        sta     $FFCD
        sta     $FFCE
        sta     $FFD0
        sta     $FFD2
    }
    PIA1B = (PIA1B & 0x07) | 0xF8;      /* the VDG: RG6, black and white */
}

void scr_swap(void)
{
}

void scr_begin(void)
{
    uint8_t r;
    for (r = 0; r < SCR_ROWS; ++r)
        scr_row(r, PAL_CHAT);
}

void scr_open(uint8_t row, uint8_t p)
{
    open_row = row;
    open_kind = look[p];
    memset(made, open_kind == BAR ? ' ' | REV : ' ', SCR_COLS);
}

void scr_close(void)
{
    kind[open_row] = open_kind;
    row_paint(made, CELLS(open_row), AT(open_row), SCR_COLS);
    open_row = 0xFF;
}

void scr_row(uint8_t row, uint8_t p)
{
    scr_open(row, p);
    scr_close();
}

void scr_put(uint8_t row, uint8_t col, uint8_t ink, const char *s, uint8_t n)
{
    static uint8_t run[SCR_COLS];
    uint8_t *d = row == open_row ? made + col : run;
    uint8_t i, rev = (row == open_row ? open_kind : kind[row]) ? REV : 0;
    if (ink == INK_LIT || ink == INK_LATE || ink == INK_NUMBER)
        rev ^= REV;
    if (col >= SCR_COLS)
        return;
    if (n > SCR_COLS - col)
        n = SCR_COLS - col;
    if (!n)
        return;
    for (i = 0; i < n; ++i)
        d[i] = (uint8_t)s[i] | rev;
    if (row != open_row)
        row_paint(run, CELLS(row) + col, AT(row) + col, n);
}

void scr_up(uint8_t row, uint8_t n)
{
    uint8_t i;
    --n;
    row_up(AT(row), AT(row + 1), (uint16_t)n << 4);
    row_up(CELLS(row), CELLS(row + 1), (uint16_t)n << 1);
    for (i = row; i < row + n; ++i)
        kind[i] = kind[i + 1];
}

void scr_show(void)
{
}
