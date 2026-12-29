/*
 * h19.c -- the H19's screen (h19.h): the cells the game wants, the cells
 * the terminal shows, and the sending of the difference down the
 * terminal's line (FujiNet Golf's, less its graphics). At 9600 baud that is
 * a byte a millisecond, sixteen a frame: nothing goes twice, and what goes
 * goes the cheapest way the terminal has.
 *
 * Rows go top to bottom; in a row only the cells that differ are sent. The
 * cursor gets to a cell the cheapest of these ways: it is there; up to
 * three cells to the right, by sending the cells between again; up to
 * three to the left, by backspaces; the row below (never from row 23,
 * where a line feed would scroll), by a line feed, with a carriage return
 * for column 0, or two cells either way as above; else by ESC Y. Reverse
 * video (ESC p, ESC q) is switched only when a cell needs the other, and
 * left as it is between rows. From a cell that differs to the row's end,
 * when the cells to go blank are three or more than the cells that are
 * already right, ESC K wipes the lot and what was right goes again.
 *
 * The chat moves by the terminal's own hand (ESC M, a line deleted; ESC L,
 * one inserted): six bytes and the new row, not twenty-two rows. The last of the 24 rows
 * comes in blank; the 25th line, where one types, stays.
 *
 * The bytes go into the console's ring (h89io.asm), which the 8250's own
 * interrupt, the clock's and every wait empty into it. A flush stops when
 * the ring is full and goes on from that cell at the next: nothing waits.
 * The sending of a row is h19row.asm.
 */
#include <string.h>
#include "h19.h"
#include "h89.h"
#include "plat.h"

#define ESC 0x1B

static uint8_t want[H19_ROWS][H19_COLS];
static uint8_t have[H19_ROWS][H19_COLS];
uint8_t *h19_row[H19_ROWS];             /* (the rows change places as the chat goes up) */
uint8_t *h19_shown[H19_ROWS];           /* each row of what the terminal shows */
static uint8_t dirty[H19_ROWS];         /* the row may differ */
static uint8_t dirty_rows;              /* ...and how many rows may */
uint8_t h19_crow, h19_ccol, h19_crev;   /* the terminal's cursor; H19_REV when its video is reversed */
uint8_t h19_srow, h19_scol, h19_slast, h19_stale, h19_kept; /* the row being sent, and how far (h19row.asm) */
uint8_t h19_until;                      /* the jiffy a flush ends at */
static uint8_t sending;                 /* ...and that one is */

static void send_all(const char *text)
{
    while (*text)
        con_put((uint8_t)*text++);
}

/* the ring emptied and the last bit gone */
static void drain(void)
{
    while (!con_idle())
        con_pump();
}

/* ESC z (the power-up modes: no hold screen, no insert, block cursor...)
 * sent and done. A real H19 resetting drops what comes meanwhile (the
 * ESC x5 after it was lost on a real H89, and the cursor showed): nothing
 * follows it for a quarter of a second. */
static void settle(void)
{
    uint16_t from;
    send_all("\033z");
    drain();
    from = ticks_now();
    while ((uint16_t)(ticks_now() - from) < 125)
        con_pump();
}

/* Normal video, no graphics, the cursor off, no key click, no line feed or
 * carriage return of the terminal's own, no wrap at a row's end (a cell
 * written in column 80 stays there), the keypad shifted (its arrows are
 * ESC A-D), the 25th line on and blank, the cursor home. */
static const char modes[] =
    "\033q\033G\033x5\033x2\033y8\033y9\033w\033t\033x1\033E\033Y8 \033l\033H";

static void blank(void)
{
    memset(have, H19_BLANK, sizeof(have));
    h19_crow = h19_ccol = h19_crev = 0;
}

void h19_init(void)
{
    uint8_t row;
    for (row = 0; row < H19_ROWS; ++row) {
        h19_row[row] = want[row];
        h19_shown[row] = have[row];
    }
    settle();
    send_all(modes);
    memset(want, H19_BLANK, sizeof(want));
    memset(dirty, 0, sizeof(dirty));
    blank();
    dirty_rows = 0;
    h19_srow = sending = 0;
}

void h19_exit(void)
{
    drain();
    send_all("\033q\033y1\033E");       /* normal video, the 25th line off */
    settle();
}

void h19_touch(uint8_t row)
{
    if (!dirty[row]) {
        dirty[row] = 1;
        ++dirty_rows;
    }
    h89_idle = 0;                       /* (a rig waits on it: never true with a row to send) */
    if (sending && row == h19_srow)
        sending = 0;                    /* (its counts are stale: the row begins again) */
}

/* ESC E: rows 0-23 of the terminal blank, its cursor home. On the 25th
 * line it would wipe only that line: the cursor leaves it first. */
void h19_clear(void)
{
    uint8_t row;
    memset(want, H19_BLANK, sizeof(want));
    if (h19_crow == H19_LAST) {
        con_put(ESC);
        con_put('H');
    }
    con_put(ESC);
    con_put('E');
    for (row = 0; row < H19_LAST; ++row)
        memset(h19_shown[row], H19_BLANK, H19_COLS);
    h19_crow = h19_ccol = 0;
    memset(dirty, 0, sizeof(dirty));
    dirty_rows = 0;
    h19_srow = sending = 0;
    h19_touch(H19_LAST);
}

/* what the terminal shows is not known (the line garbled it, or the user
 * says so): its modes again, and every cell */
void h19_repaint(void)
{
    uint8_t row;
    send_all(modes);
    blank();
    sending = 0;
    for (row = 0; row < H19_ROWS; ++row)
        h19_touch(row);
}

void h19_bell(void)
{
    con_put(7);
}

/* what both ways of moving the rows begin with: the cursor at the row (all
 * the lines moved in a row need it once), ESC and the letter */
static void lines(uint8_t row, uint8_t letter)
{
    if (sending)
        h19_touch(h19_srow);            /* (the row being sent changes its place) */
    if (h19_crow != row || h19_ccol) {
        con_put(ESC);
        con_put('Y');
        con_put(' ' + row);
        con_put(' ');
        h19_crow = row;
        h19_ccol = 0;
    }
    con_put(ESC);
    con_put(letter);
}

/* the row that went off comes in again, blank, at `row` */
static void fresh(uint8_t row, uint8_t *wanted, uint8_t *shown, uint8_t soiled)
{
    h19_row[row] = wanted;
    h19_shown[row] = shown;
    dirty[row] = 0;
    if (soiled)
        --dirty_rows;
    memset(wanted, H19_BLANK, H19_COLS);
    memset(shown, H19_BLANK, H19_COLS);
}

void h19_up(uint8_t row)
{
    uint8_t *wanted = h19_row[row], *shown = h19_shown[row], soiled, count = H19_LAST - 1 - row;
    lines(row, 'M');
    soiled = dirty[row];
    memmove(h19_row + row, h19_row + row + 1, count * sizeof(h19_row[0]));
    memmove(h19_shown + row, h19_shown + row + 1, count * sizeof(h19_row[0]));
    memmove(dirty + row, dirty + row + 1, count);
    fresh(H19_LAST - 1, wanted, shown, soiled);
}

void h19_down(uint8_t row)
{
    uint8_t *wanted = h19_row[H19_LAST - 1], *shown = h19_shown[H19_LAST - 1], soiled, count = H19_LAST - 1 - row;
    lines(row, 'L');
    soiled = dirty[H19_LAST - 1];
    memmove(h19_row + row + 1, h19_row + row, count * sizeof(h19_row[0]));
    memmove(h19_shown + row + 1, h19_shown + row, count * sizeof(h19_row[0]));
    memmove(dirty + row + 1, dirty + row, count);
    fresh(row, wanted, shown, soiled);
}

/* ---- the sending ---- */

uint8_t h19_row_begin(void);            /* 0: nothing differs in row h19_srow */
uint8_t h19_row_send(void);             /* 0: the ring is full, more next time */

/* Much of the screen waits (a page of chat, a new screen): the pass may
 * send for three jiffies, not one. */
#define MUCH_ROWS 6

uint8_t h19_flush(void)
{
    uint8_t left;
    h19_until = (uint8_t)frame_count + (dirty_rows >= MUCH_ROWS ? 3 : 1);
    for (;;) {
        if (!sending) {
            if (!dirty_rows)            /* (known without a look at every row: this is every pass) */
                return 1;
            if ((int8_t)(h19_until - (uint8_t)frame_count) <= 0)
                return 0;               /* (rows read and found right take time too) */
            for (left = H19_ROWS; left && !dirty[h19_srow]; --left)
                if (++h19_srow == H19_ROWS)
                    h19_srow = 0;
            if (!left)
                return 1;
            dirty[h19_srow] = 0;
            --dirty_rows;
            if (!h19_row_begin()) {
                if (++h19_srow == H19_ROWS)
                    h19_srow = 0;
                continue;
            }
            sending = 1;
        }
        if (!h19_row_send())
            return 0;
        sending = 0;
        if (++h19_srow == H19_ROWS)
            h19_srow = 0;
    }
}
