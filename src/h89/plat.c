/*
 * plat.c -- the Heathkit H89 (Heath/Zenith CP/M 2.2.04 or HDOS 2.0, the H19
 * terminal, the H89-ESP32 FujiNet card): start-up, the frame clock and
 * quitting. From FujiNet Golf's.
 *
 * The clock is the 2 ms interrupt, counted in 60ths of a second by
 * h89io.asm. A pass of the game is a jiffy at least: it sends what the
 * terminal's line takes until its jiffy ends (h19_flush), and waits for
 * the jiffy to end if it was done sooner. A pass that took longer is not
 * made up: the next begins at once.
 */
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#include "nstrans.h"
#include "h19.h"
#include "h89.h"

#define STACK_ROOM 384

uint8_t h89_idle;                       /* the screen is all sent */
uint8_t h89_stall;                      /* for the rig: the most jiffies a pass took (it clears it) */
static uint16_t seed = 0x1234;
extern uint8_t _BSS_END_tail[];

void plat_init(void)
{
#ifndef __HDOS__
    /* (HDOS: tpa.asm has made sure of the room) */
    uint16_t top = *(uint16_t *)6, end = (uint16_t)_BSS_END_tail;
    if (top < end + STACK_ROOM) {
        os_print("FUJIACRO NEEDS MORE MEMORY: A LARGER CP/M\r\n$");
        os_exit();
    }
#endif
    if (!con_install()) {
        os_print("FUJIACRO: THIS SYSTEM IS NOT ONE IT KNOWS\r\n$");
        os_exit();
    }
    seed ^= ticks_now();                /* (how long the machine has been on) */
    if (!seed)
        seed = 1;
    h19_init();
    snd_init();
    input_init();
    scr_init();
}

/* the terminal and the keyboard as they were, and back to the system */
void plat_quit(void)
{
    nst_close();
    h19_exit();
    con_remove();
    os_exit();
}

static uint16_t now(void)
{
    uint16_t jiffy;
    __asm__("di");                      /* (the interrupt changes it) */
    jiffy = frame_count;
    __asm__("ei");
    return jiffy;
}

void frame_wait(void)
{
    static uint16_t seen;
    uint16_t jiffy, took;
    h89_idle = h19_flush() && con_flushed();
    con_wait((uint8_t)seen);            /* (at once, if the jiffy the pass began in is over) */
    jiffy = now();
    took = jiffy - seen;
    if (took > h89_stall && took < 256)
        h89_stall = (uint8_t)took;
    seen = jiffy;
    seed += jiffy;
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
