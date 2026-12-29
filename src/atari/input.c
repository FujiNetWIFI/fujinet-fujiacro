/*
 * input.c -- the keyboard, and joystick 0 up and down for the arrows. The
 * OS's keyboard IRQ leaves each key in CH, the VBI (dsp.s) takes it into
 * key_raw, so typing is not lost under a long pass. The OS's own repeat is in
 * the part of the VBI we skip (dsp.s): it is made here.
 */
#ifdef __ATARI__

#include <stdint.h>
#include "input.h"

#define PORTA  (*(volatile uint8_t *)0xD300)
#define SKSTAT (*(volatile uint8_t *)0xD20F)

#define FIRST_REPEAT 24         /* frames held before a key repeats, and between */
#define NEXT_REPEAT  4
#define K_CAPS 1

extern volatile uint8_t key_raw[8], key_n;

uint8_t inp_hook_key;
uint8_t inp_passes;                     /* (for the rigs: how long the game's passes are) */

static uint8_t queue[16], q_in, q_out;
static uint8_t held, wait_n, stick, caps;

/* keyboard code (bits 0-5) -> ASCII, 0 none: plain, with Shift */
static const char plain[64] = {
    'l', 'j', ';', 0,   0,   'k', '+', '*', 'o', 0,   'p', 'u', 13,  'i', '-', '=',
    'v', 0,   'c', 0,   0,   'b', 'x', 'z', '4', 0,   '3', '6', 27,  '5', '2', '1',
    ',', ' ', '.', 'n', 0,   'm', '/', 0,   'r', 0,   'e', 'y', 0,   't', 'w', 'q',
    '9', 0,   '0', '7', 8,   '8', '<', '>', 'f', 'h', 'd', 0,   K_CAPS, 'g', 's', 'a',
};
static const char shift[64] = {
    'L', 'J', ':', 0,   0,   'K', '\\', '^', 'O', 0,  'P', 'U', 13,  'I', '_', '|',
    'V', 0,   'C', 0,   0,   'B', 'X', 'Z', '$', 0,   '#', '&', 27,  '%', '"', '!',
    '[', ' ', ']', 'N', 0,   'M', '?', 0,   'R', 0,   'E', 'Y', 0,   'T', 'W', 'Q',
    '(', 0,   ')', '\'', 8,  '@', '<', '>', 'F', 'H', 'D', 0,   K_CAPS, 'G', 'S', 'A',
};

void input_init(void)
{
    key_n = 0;
}

static void typed(uint8_t c)
{
    uint8_t n = (q_in + 1) & 15;
    if (c && n != q_out) {
        queue[q_in] = c;
        q_in = n;
    }
}

static uint8_t ascii(uint8_t k)
{
    uint8_t c;
    if (k & 0x80)                       /* Control: the arrows */
        return (k & 0x3F) == 14 ? KEY_UP : (k & 0x3F) == 15 ? KEY_DOWN : 0;
    c = k & 0x40 ? shift[k & 0x3F] : plain[k];
    if (c == K_CAPS) {
        caps = !caps;
        return 0;
    }
    return caps && c >= 'a' && c <= 'z' ? c - 32 : c;
}

void input_poll(void)
{
    uint8_t c, i;
    ++inp_passes;

    if (key_n) {
        i = 0;
        do
            typed(held = ascii(key_raw[i]));
        while (++i < key_n);
        key_n = 0;
        wait_n = FIRST_REPEAT;
    } else if (SKSTAT & 0x04) {
        held = 0;                       /* let go */
    }
    c = ~PORTA & 3;                     /* 1 up, 2 down */
    if (c != stick) {
        stick = c;
        held = c == 1 ? KEY_UP : c == 2 ? KEY_DOWN : 0;
        typed(held);
        wait_n = FIRST_REPEAT;
    } else if (c) {
        held = c == 1 ? KEY_UP : KEY_DOWN;
    }
    if (held && held != KEY_RETURN && held != KEY_ESC && --wait_n == 0) {
        typed(held);
        wait_n = NEXT_REPEAT;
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

#endif
