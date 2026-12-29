/*
 * scr.c -- the text screen (scr.h) on the Atari: 24 rows of ANTIC 2 in the
 * OS font. A row's kind is its background and how bright its letters are
 * (one hue to a row); an ink can only be reversed letters.
 */
#include <string.h>
#include "atari.h"
#include "scr.h"
#include "plat.h"

extern uint8_t dsp_dma, dl_text[], rw_c1[], rw_c2[];
void dsp_init(void);

#define TEXT ((uint8_t *)TEXT_ADDR)

/* text brightness, background: by PAL_* */
static const uint8_t pal[N_PALS][2] = {
    { 0x0C, 0x00 },             /* CHAT */
    { 0x08, 0x00 },             /* SYSTEM */
    { 0x0C, 0xB2 },             /* NOTE: green */
    { 0x0E, 0x14 },             /* DEAL: gold */
    { 0x0E, 0x84 },             /* ENTRY: blue */
    { 0x0E, 0x54 },             /* WIN: purple */
    { 0x0C, 0x00 },             /* RESULT */
    { 0x0E, 0x86 },             /* HEAD */
    { 0x0C, 0x92 },             /* SCORE */
    { 0x0E, 0x04 },             /* INPUT: grey */
    { 0x0E, 0x34 },             /* TITLE: red */
    { 0x00, 0x1C },             /* HILITE: black on yellow */
};

static uint8_t *line_at[SCR_ROWS];
static uint8_t made[SCR_COLS], open_row = 0xFF, open_pal;

/* A PAL GTIA shows a hue about one step on from NTSC's: back it off. */
static uint8_t hue(uint8_t c)
{
    return (GTIA_PAL & 0x0E) == 0 && c >= 0x20 ? c - 0x10 : c;
}

void scr_init(void)
{
    uint8_t r;
    uint8_t *t = TEXT;
    for (r = 0; r < SCR_ROWS; ++r, t += SCR_COLS)
        line_at[r] = t;
    dsp_dma = 0;
    dsp_init();
    scr_begin();
    scr_show();
}

void scr_begin(void)
{
    uint8_t r;
    dsp_dma = 0;
    frame_wait();
    for (r = 0; r < SCR_ROWS; ++r)
        scr_row(r, PAL_CHAT);
}

void scr_row(uint8_t row, uint8_t p)
{
    memset(line_at[row], 0, SCR_COLS);
    rw_c1[row] = pal[p][0];
    rw_c2[row] = hue(pal[p][1]);
}

void scr_put(uint8_t row, uint8_t col, uint8_t ink, const char *s, uint8_t n)
{
    uint8_t *d = row == open_row ? made : line_at[row];
    uint8_t c, inv = ink == INK_LIT || ink == INK_LATE || ink == INK_NUMBER ? 0x80 : 0;
    n += col;
    if (n > SCR_COLS)
        n = SCR_COLS;
    for (; col < n; ++col) {
        c = *s++;
        d[col] = (c < 32 ? c + 64 : c < 96 ? c - 32 : c) | inv;
    }
}

void scr_open(uint8_t row, uint8_t p)
{
    memset(made, 0, SCR_COLS);
    open_row = row;
    open_pal = p;
}

void scr_close(void)
{
    memcpy(line_at[open_row], made, SCR_COLS);
    rw_c1[open_row] = pal[open_pal][0];
    rw_c2[open_row] = hue(pal[open_pal][1]);
    open_row = 0xFF;
}

void scr_up(uint8_t row, uint8_t n)
{
    memmove(line_at[row], line_at[row + 1], (n - 1) * SCR_COLS);
    memmove(rw_c1 + row, rw_c1 + row + 1, n - 1);
    memmove(rw_c2 + row, rw_c2 + row + 1, n - 1);
}

void scr_show(void)
{
    uint8_t r, p = 0;
    dl_text[p++] = 0x70;
    dl_text[p++] = 0x70;
    dl_text[p++] = 0x70;
    dl_text[p++] = 0xC2;            /* row 0, LMS, its DLI loads row 1 */
    dl_text[p++] = (uint8_t)TEXT_ADDR;
    dl_text[p++] = TEXT_ADDR >> 8;
    for (r = 1; r < SCR_ROWS; ++r)
        dl_text[p++] = r + 1 < SCR_ROWS ? 0x82 : 0x02;
    dl_text[p++] = 0x41;
    dl_text[p++] = (uint8_t)(uint16_t)dl_text;
    dl_text[p] = (uint16_t)dl_text >> 8;
    dsp_dma = 0x22;                 /* normal width, no players */
}
