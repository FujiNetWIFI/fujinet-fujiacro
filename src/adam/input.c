/*
 * input.c -- the Adam's keyboard and controller 1.
 *
 * The keyboard is an AdamNet device that sends characters (and repeats
 * them); up and down look back through the chat, the left arrow and DELETE
 * delete as BACKSPACE. The controller's stick looks back too, and its keypad
 * types digits: enough to vote with. * is ESCAPE, # is RETURN.
 */
#include "input.h"
#include "adam.h"

uint8_t inp_hook_key;
uint8_t inp_passes;                     /* (for the rigs: how long the game's passes are) */

static uint8_t queue[16], q_in, q_out;
static uint8_t pad_prev = 0x0F, stick_prev, stick_t;

#define K_UP     0xA0
#define K_DOWN   0xA2
#define K_LEFT   0xA3
#define K_DELETE 0x97

void input_init(void)
{
    eos_kbd_start();
}

static void typed(uint8_t c)
{
    uint8_t n = (q_in + 1) & 15;
    if (n != q_out) {
        queue[q_in] = c;
        q_in = n;
    }
}

/* the keypad's raw code as a key */
static const uint8_t pad_key[16] = {
    KEY_NONE, '8', '4', '5', KEY_NONE, '7', KEY_RETURN, '2',
    KEY_NONE, KEY_ESC, '0', '9', '3', '1', '6', KEY_NONE,
};

void input_poll(void)
{
    uint8_t c = eos_kbd_end();
    ++inp_passes;
    if (c) {                            /* (0: still waiting) */
        eos_kbd_start();
        switch (c) {
        case 1:                         /* it failed: asked again */
            break;
        case K_UP:
            typed(KEY_UP);
            break;
        case K_DOWN:
            typed(KEY_DOWN);
            break;
        case K_LEFT:
        case K_DELETE:
            typed(KEY_BACK);
            break;
        default:
            if (c == KEY_BACK || c == KEY_RETURN || c == KEY_ESC || (c >= ' ' && c < 127))
                typed(c);
        }
    }
    joy_read();
    c = joy_ctl[3];
    if (c != pad_prev) {
        pad_prev = c;
        if (pad_key[c] != KEY_NONE)
            typed(pad_key[c]);
    }
    c = joy_ctl[0] & 5;                 /* 1 north, 4 south */
    if (c != stick_prev) {
        stick_prev = c;
        stick_t = 1;
    }
    if (c && --stick_t == 0) {
        stick_t = 20;                   /* held: again */
        typed(c & 1 ? KEY_UP : KEY_DOWN);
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
