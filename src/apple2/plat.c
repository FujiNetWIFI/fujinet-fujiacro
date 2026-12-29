/*
 * plat.c -- Apple II start-up and the 60 Hz clock (FujiNet Golf's).
 *
 * One program for every Apple II with 64K. The clock is lowlevel.s's
 * frame_tick: a Mockingboard's timer when there is one, else the vertical
 * blank; a II or II+ has neither, and counts its own passes. When a pass
 * took longer than a jiffy, frame_wait returns at once; a long stall (a
 * SmartPort call, an appkey) is let go rather than raced after.
 */
#include <apple2.h>
#include <stdlib.h>
#include "proto.h"
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#include "nstrans.h"
#include "a2.h"

#define CATCH_UP 30             /* jiffies behind: past this (a stall), let them go */
#define PAD 11                  /* clock 4: a pass's wait, in 4 parts of so many 256 cycles */

uint8_t plat_caps;

static uint16_t seed = 0x1234;

void plat_init(void)
{
    uint8_t t = get_ostype();
    clk_iie = t >= APPLE_IIE;
    if (!clk_iie)
        plat_caps = CAP_UPPER;
    clk_init(mb_detect() ? 3 : t >= APPLE_IIGS ? 1 : t >= APPLE_IIC ? 2 : clk_iie ? 0 : 4);
    if (clk_mode < 2)
        clk_pal = vbl_pal();
    snd_init();
    input_init();
    scr_init();
}

void plat_quit(void)
{
    nst_close();
    snd_stop();
    exit(0);
}

void frame_wait(void)
{
    static uint16_t seen;
    uint8_t i;
    uint16_t d;
    frame_tick();
    seed += frame_count;
    if (clk_mode == 4) {
        /* No clock (a II or II+ with no Mockingboard): a pass is a jiffy,
         * and lasts about one by waiting out what its work leaves. */
        for (i = 0; i < 4; ++i) {
            spin(PAD);
            frame_tick();
        }
        jiffy();
        return;
    }
    d = frame_count - seen;
    if (d > CATCH_UP) {
        seen = frame_count - 1;
        d = 1;
    }
    if (d < 2)
        while (frame_count == seen)
            frame_tick();
    ++seen;
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
