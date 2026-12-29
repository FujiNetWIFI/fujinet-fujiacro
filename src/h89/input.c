/*
 * input.c -- the H19's keyboard (bytes from h89io.asm's ring).
 *
 * The keypad is shifted (h19.c: ESC t): its 8 and 2 are the arrows up and
 * down (ESC A, ESC B), which look back through the chat; 4 (ESC D) deletes
 * as BACK SPACE and DELETE do. f1 turns the bell off and on, f5 or ERASE
 * draws the screen again.
 *
 * A lone ESC is the ESC key; one with a letter right after it is a key's
 * sequence. The terminal sends the two a millisecond apart (half that at
 * 19200 baud).
 */
#include "input.h"
#include "plat.h"
#include "h19.h"
#include "h89.h"

#define ESC_WAIT 2              /* jiffies for a sequence's letter */

uint8_t inp_hook_key;
uint8_t inp_passes;                     /* (for the rig: how long the game's passes are) */

static uint8_t queue[32], q_in, q_out;
static uint8_t esc_on;
static uint16_t esc_at;

void input_init(void)
{
}

static void typed(uint8_t chr)
{
    uint8_t next = (q_in + 1) & 31;
    if (next != q_out) {
        queue[q_in] = chr;
        q_in = next;
    }
}

/* the letter after an ESC */
static void sequence(uint8_t chr)
{
    switch (chr) {
    case 'A': typed(KEY_UP); break;
    case 'B': typed(KEY_DOWN); break;
    case 'D': typed(KEY_BACK); break;
    case 'S': snd_toggle_mute(); break;                 /* f1 */
    case 'W':                                           /* f5 */
    case 'J':                                           /* ERASE */
    case 'E': h19_repaint(); break;                     /* SHIFT ERASE */
    }
}

void input_poll(void)
{
    int got;
    uint8_t chr;

    ++inp_passes;
    while (((q_in + 1) & 31) != q_out && (got = kbd_get()) >= 0) {
        chr = (uint8_t)got;
        if (esc_on) {
            esc_on = 0;
            if (chr != KEY_ESC) {
                sequence(chr);
                continue;
            }
            typed(KEY_ESC);             /* ESC, ESC */
        }
        if (chr == KEY_ESC) {
            esc_on = 1;
            esc_at = frame_count;
            continue;
        }
        if (chr == 127)
            chr = KEY_BACK;
        if (chr >= ' ' || chr == KEY_BACK || chr == KEY_RETURN)
            typed(chr);
    }
    if (esc_on && (uint16_t)(frame_count - esc_at) >= ESC_WAIT) {
        esc_on = 0;
        typed(KEY_ESC);
    }
    if (inp_hook_key) {
        typed(inp_hook_key);
        inp_hook_key = 0;
    }
}

uint8_t input_key(void)
{
    uint8_t chr;
    if (q_in == q_out)
        return KEY_NONE;
    chr = queue[q_out];
    q_out = (q_out + 1) & 31;
    return chr;
}
