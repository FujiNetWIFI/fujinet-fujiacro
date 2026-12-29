/*
 * scr3.c -- the text screen (scr.h) on the CoCo 3: the GIME's own 40x24
 * text at $1000 (block $38), a letter and its attribute a cell: bits 5-3
 * the ink (palette slots 8-15), 2-0 the ground (slots 0-7), 6 underlined.
 *
 * The palette's codes mean one thing on an RGB monitor and another on a
 * composite one or a television. The grounds are codes under 16, which are
 * dark on both, so the letters can be read either way; CLEAR changes over.
 */
#include <string.h>
#include "cocoplat.h"
#include "scr.h"
#include "plat.h"

#define ATTR(ink, ground) ((ink) << 3 | (ground))
enum { G_BLACK, G_GREEN, G_GOLD, G_NAVY, G_BLUE, G_PURPLE, G_GREY, G_YELLOW };
enum { I_WHITE, I_GREY, I_BLACK, I_CYAN, I_YELLOW, I_GREEN, I_PINK, I_ORANGE };

/* the slots, 0-7 the grounds and 8-15 the inks: RGB (RGBrgb), composite
 * (brightness and hue) */
static const uint8_t slots[2][16] = {
    { 0, 2, 6, 1, 9, 12, 7, 54, 63, 56, 0, 27, 54, 26, 45, 38 },
    { 0, 2, 6, 12, 28, 10, 16, 52, 48, 32, 0, 46, 52, 34, 41, 38 },
};

static const uint8_t look[N_PALS] = {
    ATTR(I_WHITE, G_BLACK),             /* CHAT */
    ATTR(I_GREY, G_BLACK),              /* SYSTEM */
    ATTR(I_WHITE, G_GREEN),             /* NOTE */
    ATTR(I_WHITE, G_GOLD),              /* DEAL */
    ATTR(I_WHITE, G_NAVY),              /* ENTRY */
    ATTR(I_WHITE, G_PURPLE),            /* WIN */
    ATTR(I_WHITE, G_BLACK),             /* RESULT */
    ATTR(I_WHITE, G_BLUE),              /* HEAD */
    ATTR(I_WHITE, G_NAVY),              /* SCORE */
    ATTR(I_WHITE, G_GREY),              /* INPUT */
    ATTR(I_WHITE, G_PURPLE),            /* TITLE */
    ATTR(I_BLACK, G_YELLOW),            /* HILITE */
};
static const uint8_t seat_ink[5] = { I_CYAN, I_PINK, I_YELLOW, I_GREEN, I_ORANGE };

#define ROW_BYTES (SCR_COLS * 2)
#define AT(row) (SCREEN + (uint16_t)(row) * ROW_BYTES)

static uint8_t kind[SCR_ROWS];
static uint8_t made[ROW_BYTES], open_row = 0xFF, open_kind;
static uint8_t composite;

static void colors(void)
{
    uint8_t i;
    for (i = 0; i < 16; ++i)
        ((volatile uint8_t *)0xFFB0)[i] = slots[composite][i];
}

static void blank(uint8_t *d, uint8_t attr)
{
    uint8_t i;
    for (i = 0; i < SCR_COLS; ++i) {
        *d++ = ' ';
        *d++ = attr;
    }
}

void scr_init(void)
{
    scr_begin();
    colors();
    *(volatile uint8_t *)0xFF90 = 0x4C;     /* CoCo 3 mode, MMU on, constant page */
    *(volatile uint8_t *)0xFF98 = 0x03;     /* text, 8 lines a row */
    *(volatile uint8_t *)0xFF99 = 0x05;     /* 192 lines, 40 columns with attributes */
    *(volatile uint8_t *)0xFF9A = 0x00;     /* the border: black */
    *(volatile uint8_t *)0xFF9C = 0x00;
    *(volatile uint8_t *)0xFF9D = 0xE2;     /* the screen: $71000 / 8 */
    *(volatile uint8_t *)0xFF9E = 0x00;
    *(volatile uint8_t *)0xFF9F = 0x00;
}

void scr_swap(void)
{
    composite ^= 1;
    colors();
}

void scr_begin(void)
{
    uint8_t r;
    for (r = 0; r < SCR_ROWS; ++r)
        scr_row(r, PAL_CHAT);
}

void scr_row(uint8_t row, uint8_t p)
{
    kind[row] = look[p];
    blank(AT(row), look[p]);
}

void scr_put(uint8_t row, uint8_t col, uint8_t ink, const char *s, uint8_t n)
{
    uint8_t *d = row == open_row ? made : AT(row);
    uint8_t attr = row == open_row ? open_kind : kind[row], c;
    if (ink == INK_LIT || ink == INK_LATE || ink == INK_NUMBER)
        attr = ATTR(I_BLACK, G_YELLOW);
    else if (ink == INK_LETTER || ink == INK_ME)
        attr = (attr & 7) | I_YELLOW << 3;
    else if (ink == INK_HINT)
        attr = (attr & 7) | I_CYAN << 3;
    else if (ink >= INK_SEAT)
        attr = (attr & 7) | seat_ink[(uint8_t)(ink - INK_SEAT) % 5] << 3;
    n += col;
    if (n > SCR_COLS)
        n = SCR_COLS;
    for (d += (uint16_t)col * 2; col < n; ++col) {
        c = *s++;
        if (c == '_') {                 /* (the GIME has an arrow there) */
            *d++ = ' ';
            *d++ = attr | 0x40;
        } else {
            *d++ = c;
            *d++ = attr;
        }
    }
}

void scr_open(uint8_t row, uint8_t p)
{
    open_row = row;
    open_kind = look[p];
    blank(made, open_kind);
}

void scr_close(void)
{
    kind[open_row] = open_kind;
    row_up(AT(open_row), made, ROW_BYTES / 16);
    open_row = 0xFF;
}

void scr_up(uint8_t row, uint8_t n)
{
    uint8_t i;
    --n;
    row_up(AT(row), AT(row + 1), (uint16_t)n * (ROW_BYTES / 16));
    for (i = row; i < row + n; ++i)
        kind[i] = kind[i + 1];
}

void scr_show(void)
{
}
