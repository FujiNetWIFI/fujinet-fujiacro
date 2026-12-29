/*
 * scr.c -- the text screen (scr.h) on the PC: 80x25, letters and attributes
 * at B800 (B000 on a monochrome card). Everything is written to a copy in
 * memory, and once a pass the cells that changed go to the screen: a row
 * made again never blinks, and several rows of chat move up as one.
 *
 * The colors are the CGA's sixteen. A VGA's (or MCGA's) are mixed anew,
 * softer and easier to read; an EGA's purple is made a dark one. A machine
 * without color (a monochrome card, or a CGA the user put in MODE BW80)
 * gets bright and reversed letters instead.
 */
#include <string.h>
#include <dos.h>
#include <i86.h>
#include "scr.h"
#include "plat.h"
#include "msdos.h"

static const uint8_t look[2][N_PALS] = {
    {   0x07, 0x08, 0x03, 0x0E, 0x0E, 0x0F, 0x07,       /* CHAT SYSTEM NOTE DEAL ENTRY WIN RESULT */
        0x1F, 0x07, 0x07, 0x5F, 0x70 },                 /* HEAD SCORE INPUT TITLE HILITE */
    {   0x07, 0x07, 0x07, 0x0F, 0x07, 0x0F, 0x07,
        0x70, 0x07, 0x07, 0x70, 0x70 },
};
static const uint8_t seat_ink[5] = { 0x0B, 0x0D, 0x0E, 0x0A, 0x0C };

static uint16_t want[SCR_ROWS][SCR_COLS], shown[SCR_ROWS][SCR_COLS];
static uint8_t attr[SCR_ROWS], dirty[SCR_ROWS];
static uint16_t made[SCR_COLS];         /* the row between scr_open and scr_close */
static uint8_t open_row = 0xFF, open_attr;
static uint8_t mono, side;              /* side: the chat's columns while the panel is up, else 0 */

/* a VGA's colors, 6 bits each: attribute n is DAC register dac[n] */
static const uint8_t dac[16] = { 0, 1, 2, 3, 4, 5, 20, 7, 56, 57, 58, 59, 60, 61, 62, 63 };
static const uint8_t rgb[16][3] = {
    {  0,  0,  0 }, {  6, 12, 38 }, { 10, 36, 14 }, { 20, 46, 46 },
    { 44, 10, 12 }, { 30, 10, 42 }, { 44, 28,  6 }, { 48, 48, 50 },
    { 33, 33, 38 }, { 28, 36, 63 }, { 30, 60, 30 }, { 26, 58, 63 },
    { 63, 32, 30 }, { 63, 34, 58 }, { 63, 58, 24 }, { 63, 63, 63 },
};

static void colors(void)
{
    union REGS r;
    uint8_t i;
    r.w.ax = 0x1A00;                    /* a VGA or an MCGA? */
    int86(0x10, &r, &r);
    if (r.h.al == 0x1A) {
        for (i = 0; i < 16; ++i) {
            r.w.ax = 0x1010;
            r.w.bx = dac[i];
            r.h.dh = rgb[i][0];
            r.h.ch = rgb[i][1];
            r.h.cl = rgb[i][2];
            int86(0x10, &r, &r);
        }
        return;
    }
    r.h.ah = 0x12;                      /* an EGA, on its own monitor? */
    r.h.bl = 0x10;
    int86(0x10, &r, &r);
    if (r.h.bl != 0x10) {
        if (*(uint8_t __far *)MK_FP(0x40, 0x85) == 14) {
            r.w.ax = 0x1000;
            r.w.bx = 0x2905;
            int86(0x10, &r, &r);
        }
        return;
    }
    /* (a PCjr's and a Tandy's video do not snow) */
    scr_snow = !plat_pcjr && !(*(uint8_t __far *)MK_FP(0xF000, 0xC000) == 0x21);
}

void scr_init(void)
{
    union REGS r;
    r.h.ah = 0x0F;
    int86(0x10, &r, &r);
    scr_seg = 0xB800;
    r.h.al &= 0x7F;
    if (r.h.al == 7) {
        mono = 1;
        scr_seg = 0xB000;
        r.w.ax = 7;
    } else {
        mono = r.h.al == 2 && !plat_pcjr;       /* (a PCjr starts in one without color) */
        r.w.ax = mono ? 2 : 3;
    }
    int86(0x10, &r, &r);
    r.w.ax = 0x0500;                    /* page 0 */
    int86(0x10, &r, &r);
    r.h.ah = 1;                         /* no cursor: ours is a letter */
    r.w.cx = 0x2000;
    int86(0x10, &r, &r);
    if (scr_seg != 0xB000)
        colors();
    memset(shown, 0, sizeof(shown));    /* (nothing: all of it is drawn) */
    scr_begin();
}

/* the columns of a row that are its own (the panel has the rest) */
static uint8_t width(uint8_t row)
{
    return side && row && row < INPUT_ROW ? side : SCR_COLS;
}

static void blank(uint16_t *p, uint8_t a)
{
    uint16_t c = ' ' | (uint16_t)a << 8;
    uint8_t n;
    for (n = SCR_COLS; n; --n)
        *p++ = c;
}

void scr_begin(void)
{
    uint8_t i;
    side = 0;
    for (i = 0; i < SCR_ROWS; ++i)
        scr_row(i, PAL_CHAT);
}

/* The game's screen: the rows between the head and the typing line end at
 * column col, and a line down it parts them from the scores. */
void scr_panel(uint8_t col)
{
    uint8_t i;
    side = col;
    for (i = 1; i < INPUT_ROW; ++i)
        want[i][col] = 0xB3 | (mono ? 0x0700 : 0x0100);
}

void scr_open(uint8_t row, uint8_t p)
{
    open_row = row;
    open_attr = look[mono][p];
    blank(made, open_attr);
}

void scr_close(void)
{
    attr[open_row] = open_attr;
    memcpy(want[open_row], made, width(open_row) * 2);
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
    if (mono) {
        if (ink == INK_LIT || ink == INK_NUMBER || ink == INK_LATE)
            return a ^ 0x77;            /* the other way round */
        return a == 0x07 && ink != INK_TEXT && ink != INK_HINT ? 0x0F : a;
    }
    switch (ink) {
    case INK_TEXT:   return a;
    case INK_LETTER: return (a & 0x70) | 0x0E;
    case INK_LIT:    return (a & 0x70) | 0x0A;
    case INK_LATE:   return 0x4F;
    case INK_NUMBER:
    case INK_ME:     return (a & 0x70) | 0x0F;
    case INK_HINT:   return (a & 0x70) | 0x08;
    }
    return (a & 0x70) | seat_ink[(uint8_t)(ink - INK_SEAT) % 5];
}

void scr_put(uint8_t row, uint8_t col, uint8_t ink, const char *s, uint8_t n)
{
    uint8_t made_now = row == open_row, base = made_now ? open_attr : attr[row];
    uint16_t a, *p = (made_now ? made : want[row]) + col;
    if (col >= SCR_COLS)
        return;
    if (n > SCR_COLS - col)
        n = SCR_COLS - col;
    if (col > width(row))
        base = 0x07;                    /* (the panel's) */
    a = (uint16_t)inked(base, ink) << 8;
    while (n--)
        *p++ = (uint8_t)*s++ | a;
    if (!made_now)
        dirty[row] = 1;
}

void scr_up(uint8_t row, uint8_t n)
{
    uint8_t w = width(row) * 2;
    while (--n) {
        memcpy(want[row], want[row + 1], w);
        attr[row] = attr[row + 1];
        dirty[row] = 1;
        ++row;
    }
}

void scr_show(void)
{
}

void scr_flush(void)
{
    uint8_t i;
    for (i = 0; i < SCR_ROWS; ++i)
        if (dirty[i]) {
            dirty[i] = 0;
            row_show(want[i], shown[i], i * (SCR_COLS * 2), SCR_COLS);
        }
}
