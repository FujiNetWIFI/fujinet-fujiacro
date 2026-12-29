/*
 * plat.c -- the ZX Spectrum with the FujiNet card (48K, 128K, +2, +2A, +3):
 * start-up, the clock and quitting (plat.h).
 *
 * The clocks are the frame interrupt's (isr.asm): vbi_count the display's
 * frames, fifty a second, and frame_count in sixtieths.
 */
#include <arch/z80.h>
#include "input.h"
#include "plat.h"
#include "sound.h"
#include "nstrans.h"
#include "scr.h"
#include "zx.h"

uint8_t zx_kind;                /* what the card found: 1 48K, 2 128K, 3 +3 (for the rigs) */
static uint16_t seed = 0x1234;

/* the stack's room painted, for the rig's low-water mark */
static void stack_paint(void)
{
    uint8_t here, *spot = (uint8_t *)ZX_STACK_LOW;
    while (spot < &here - 32)
        *spot++ = 0xA5;
}

void plat_init(void)
{
    stack_paint();
    zx_card();                          /* the card's window in, for good: no ROM from here */
    zx_kind = zx_model();
    z80_outp(0xFE, 0);                  /* a black border */
    scr_init();
    snd_init();
    input_init();
    zx_irq();
}

/* Back to the card's CONFIG, having said goodbye to the server. If the card
 * won't, there is nowhere to go. */
void plat_quit(void)
{
    nst_close();
    snd_stop();
    frame_wait();                       /* (the chip hears it at a frame) */
    frame_wait();
    zx_reset_config();
    for (;;)
        frame_wait();
}

void frame_wait(void)
{
    static uint8_t seen;
    scr_flush();                        /* what was written this pass, on the screen */
    seed += frame_count;
    while (vbi_count == seen)
        nst_idle();
    seen = vbi_count;
}

uint8_t plat_rand(void)
{
    /* xorshift, stirred by the frame count */
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
