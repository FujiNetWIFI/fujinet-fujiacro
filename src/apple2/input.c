/*
 * input.c -- the Apple II's keyboard. lowlevel.s's frame_tick takes each
 * key from the latch as it comes; here they become input.h's. The left
 * arrow is the back space (a II+ has no DELETE); up and down are the
 * arrows, which a II+ types as Control-K and Control-J.
 */
#include <stdint.h>
#include "input.h"
#include "a2.h"

uint8_t inp_hook_key;
uint8_t inp_passes;                     /* (for the rigs: how long the game's passes are) */

static uint8_t queue[16], q_in, q_out;

void input_init(void)
{
    __asm__("bit $C010");
    key_n = 0;
}

static void typed(uint8_t c)
{
    uint8_t n = (q_in + 1) & 15;
    switch (c) {
    case 127: c = KEY_BACK; break;
    case 11:  c = KEY_UP; break;
    case 10:
    case 21:  c = KEY_DOWN; break;
    }
    if (n != q_out) {
        queue[q_in] = c;
        q_in = n;
    }
}

void input_poll(void)
{
    uint8_t i;
    ++inp_passes;
    frame_tick();
    for (i = 0; i < key_n; ++i)
        typed(key_raw[i]);
    key_n = 0;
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
