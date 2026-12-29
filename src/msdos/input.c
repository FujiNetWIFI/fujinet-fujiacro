/*
 * input.c -- the keyboard on the PC, the PCjr and the Tandy 1000: the
 * BIOS's, whose buffer is emptied every pass. Up, down and the page keys
 * look back through the chat; the left arrow and Del delete as Backspace.
 */
#include <dos.h>
#include <i86.h>
#include <bios.h>
#include "input.h"
#include "msdos.h"

uint8_t inp_hook_key;
uint8_t inp_passes;                     /* (for the rigs: how long the game's passes are) */

static uint8_t queue[16], q_in, q_out;

void input_init(void)
{
}

static void typed(uint8_t c)
{
    uint8_t n = (q_in + 1) & 15;
    if (n != q_out) {
        queue[q_in] = c;
        q_in = n;
    }
}

void input_poll(void)
{
    uint16_t k;
    uint8_t c;
    ++inp_passes;
    /* (the BIOS's buffer, head and tail: not INT 16h every pass) */
    while (((q_in + 1) & 15) != q_out &&
           *(volatile uint16_t __far *)MK_FP(0x40, 0x1A) != *(volatile uint16_t __far *)MK_FP(0x40, 0x1C)) {
        k = _bios_keybrd(_KEYBRD_READ);
        c = (uint8_t)k;
        if (c == 0 || c == 0xE0) {
            switch (k >> 8) {
            case 0x48: case 0x49: c = KEY_UP; break;
            case 0x50: case 0x51: c = KEY_DOWN; break;
            case 0x4B: case 0x53: c = KEY_BACK; break;
            default: continue;
            }
        } else if (c < 32 ? c != KEY_BACK && c != KEY_RETURN && c != KEY_ESC : c > 126)
            continue;
        typed(c);
    }
#ifdef BENCH
    c = bench_key();
    if (c)
        typed(c);
#endif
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
