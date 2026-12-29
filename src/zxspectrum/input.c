/*
 * input.c -- the ZX Spectrum's keyboard, for typing, and a Kempston joystick,
 * read by the frame interrupt (isr.asm) so that nothing typed is lost while
 * the screen or the link is busy.
 *
 * A key counts when it has been down two frames running (20 ms: contacts
 * bounce), whatever other keys are still down: typing overlaps. CAPS SHIFT
 * makes capitals (and with 2 locks them), SYMBOL SHIFT the marks printed in
 * red on the keys, those of the E mode too. The cursor keys (CAPS SHIFT 7, 6)
 * look back, CAPS SHIFT 0 or 5 deletes, BREAK (CAPS SHIFT SPACE) or EDIT
 * (CAPS SHIFT 1) is ESC. But a SPACE that follows a capital while CAPS SHIFT is
 * still down is a space: hands are slower than that.
 */
#include <arch/z80.h>
#include "input.h"
#include "zx.h"

#define KEMPSTON 0x001F
#define SAMPLES  2000
#define FIRST    25                     /* frames before a held key repeats */
#define AGAIN    4                      /* ...and between its repeats */
#define LOCK     1

uint8_t inp_hook_key;
uint8_t inp_passes;                     /* (for the rigs: how long the game's passes are) */

static uint8_t queue[32], q_in;
static volatile uint8_t q_out;
static uint8_t was[8], held[8];         /* the half-rows a frame ago; the keys that have counted */
static uint8_t busy, locked, capital;
static uint8_t rep_row, rep_bit, rep_t, rep_c;
static uint8_t stick, stick_was, stick_t;

/* by half-row (FEFE first), bit 0 first */
static const char plain[] = "\0zxcv" "asdfg" "qwert" "12345" "09876" "poiuy" "\rlkjh" " \0mnb";
static const char caps[] = "\0ZXCV" "ASDFG" "QWERT" "\x1b\1\0\0\x08" "\x08\0\0\x1c\x1d" "POIUY" "\rLKJH" "\x1b\0MNB";
static const char symbol[] = "\0:\0?/" "~|\\{}" "\0\0\0<>" "!@#$%" "_)('&" "\";\0][" "\r=+-^" " \0.,*";

void input_init(void)
{
    uint16_t i;
    stick = 1;
    for (i = 0; i < SAMPLES; ++i)
        if (z80_inp(KEMPSTON) & 0xE0) {
            stick = 0;                  /* a floating bus: no joystick */
            break;
        }
}

static void typed(uint8_t c)
{
    uint8_t n = (q_in + 1) & 31;
    if (n != q_out) {
        queue[q_in] = c;
        q_in = n;
    }
}

/* a key that counts: what it types */
static void key(uint8_t row, uint8_t at, uint8_t bit, uint8_t cs, uint8_t ss)
{
    uint8_t c;
    if (ss)
        c = symbol[at];
    else if (cs) {
        c = caps[at];
        if (c == KEY_ESC && row == 7 && capital)
            c = ' ';
        else if (c >= 'A')
            capital = 1;
    } else {
        c = plain[at];
        if (locked && c >= 'a')
            c -= 32;
    }
    if (c == LOCK) {
        locked ^= 1;
        return;
    }
    if (!c)
        return;
    typed(c);
    if (c == KEY_RETURN || c == KEY_ESC)
        c = 0;                          /* (these do not repeat) */
    rep_c = c;
    rep_row = row;
    rep_bit = bit;
    rep_t = FIRST;
}

static void keys(void)
{
    uint8_t cs = (kb_raw[0] | was[0]) & 1, ss = (kb_raw[7] | was[7]) & 2;
    uint8_t row, at = 0, now, fresh, bit;
    if (!cs)
        capital = 0;
    for (row = 0; row < 8; ++row) {
        now = kb_raw[row];
        fresh = was[row];
        was[row] = now;
        now &= fresh;                   /* down for two frames */
        fresh = held[row];
        held[row] = now;
        fresh = now & ~fresh;           /* ...and not before */
        if (row == 0)
            fresh &= 0x1E;
        if (row == 7)
            fresh &= 0x1D;
        bit = 1;
        while (fresh) {
            if (fresh & bit) {
                fresh ^= bit;
                key(row, at, bit, cs, ss);
            }
            ++at;
            bit <<= 1;
        }
        at = row + 1;
        at += at << 2;                  /* (five a half-row) */
    }
    if (rep_c) {
        if (!(held[rep_row] & rep_bit))
            rep_c = 0;
        else {
            --rep_t;
            if (!rep_t) {
                rep_t = AGAIN;
                typed(rep_c);
            }
        }
    }
}

/* once a frame, from the interrupt */
void kb_frame(void)
{
    uint8_t now = kb_read();
    if (now || busy) {
        keys();
        busy = now;                     /* (once more when all are up) */
    }
    if (stick) {
        now = z80_inp(KEMPSTON) & 0x0C; /* 4 down, 8 up */
        if (now != stick_was) {
            stick_was = now;
            stick_t = 1;
        }
        if (now) {
            --stick_t;
            if (!stick_t) {
                stick_t = 16;           /* held: again */
                typed(now & 8 ? KEY_UP : KEY_DOWN);
            }
        }
    }
    if (inp_hook_key) {
        typed(inp_hook_key);
        inp_hook_key = 0;
    }
}

void input_poll(void)
{
    ++inp_passes;
}

uint8_t input_key(void)
{
    uint8_t c, i = q_out;
    if (*(volatile uint8_t *)&q_in == i)
        return KEY_NONE;
    c = queue[i];
    q_out = (i + 1) & 31;
    return c;
}
