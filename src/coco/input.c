/*
 * input.c -- the CoCo's keyboard. The IRQ (plat.c) scans the matrix every
 * frame and queues the keys that went down; here they become input.h's.
 * Letters are small, capitals with SHIFT. LEFT is the back space, BREAK is
 * ESC, UP and DOWN look back through the chat; CLEAR is a CoCo 3's other
 * monitor. A key held down repeats.
 */
#include "cocoplat.h"
#include "input.h"
#include "plat.h"

uint8_t inp_hook_key;
uint8_t inp_passes;                     /* (for the rigs: how long the game's passes are) */

#define HELD_FIRST 30                   /* frames till a held key repeats */
#define HELD_NEXT  4                    /* ...and between its repeats */
#define SHIFTED    0x80
#define K_CLEAR    12

/* by row, then column: alone; the figures' two rows with SHIFT */
static const char keys[7][8] = {
    { '@', 'a', 'b', 'c', 'd', 'e', 'f', 'g' },
    { 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o' },
    { 'p', 'q', 'r', 's', 't', 'u', 'v', 'w' },
    { 'x', 'y', 'z', KEY_UP, KEY_DOWN, KEY_BACK, KEY_DOWN, ' ' },
    { '0', '1', '2', '3', '4', '5', '6', '7' },
    { '8', '9', ':', ';', ',', '-', '.', '/' },
    { KEY_RETURN, K_CLEAR, KEY_ESC, 0, 0, 0, 0, 0 },
};
static const char shifted[2][8] = {
    { '_', '!', '"', '#', '$', '%', '&', '\'' },
    { '(', ')', '*', '+', '<', '=', '>', '?' },
};

static uint8_t queue[16], q_in, q_out;
static uint8_t held, held_c, held_for;  /* the last key down, what it typed, frames till it repeats */
static uint16_t polled;

void input_init(void)
{
    kb_tail = kb_head;
}

static void typed(uint8_t c)
{
    uint8_t n = (q_in + 1) & 15;
    if (n != q_out) {
        queue[q_in] = c;
        q_in = n;
    }
}

static uint8_t meant(uint8_t k)
{
    uint8_t c = (k & 0x7F) >> 3, r = k & 7, a = keys[r][c];
    if (k & SHIFTED) {
        if (a >= 'a' && a <= 'z')
            a -= 32;
        else if (r == 4 || r == 5)
            a = shifted[r - 4][c];
        else if (a == '@')
            a = '_';
    }
    return a;
}

void input_poll(void)
{
    uint8_t k, n = (uint8_t)(frame_count - polled);
    polled = frame_count;
    ++inp_passes;
    while (kb_tail != kb_head) {
        k = kb_q[kb_tail];
        kb_tail = (kb_tail + 1) & 7;
        if ((k & 7) == 7)
            continue;
        held_c = meant(k);
        held = k & 0x7F;
        held_for = HELD_FIRST;
        if (held_c == K_CLEAR) {
            scr_swap();
            held_c = 0;
        } else if (held_c)
            typed(held_c);
        if (held_c == KEY_RETURN || held_c == KEY_ESC)
            held_c = 0;                 /* (these do not repeat) */
        n = 0;
    }
    if (held_c) {
        if (!(kb_rows[held >> 3] & (1 << (held & 7))))
            held_c = 0;
        else if (n < held_for)
            held_for -= n;
        else {
            held_for = HELD_NEXT;
            typed(held_c);
        }
    }
    if (inp_hook_key) {
        typed(inp_hook_key);
        inp_hook_key = 0;
    }
}

uint8_t input_key(void)
{
    uint8_t c;
    if (q_in == q_out)
        return KEY_NONE;
    c = queue[q_out];
    q_out = (q_out + 1) & 15;
    return c;
}
