/*
 * spk.c -- FujiAcro's sounds on the PC speaker: the Atari's, made a divisor
 * for PIT channel 2 a step by tools/msdos/mksfx.py. The speaker is one
 * voice: the game's sounds are heard before the talk's and the clock's.
 */
#include <conio.h>
#include <i86.h>
#include "plat.h"
#include "sound.h"
#include "msdos.h"

extern const uint8_t *const spk_cue[];  /* gen/msdos/sfx.c */

static const uint8_t *cue[2];           /* the next step: 0 the game's, 1 the talk's and the clock's */
static uint8_t left[2], state[2];       /* 0 silent, 1 a step sounds, 2 it begins at the next tick */
static uint16_t divisor[2], sounded;    /* sounded: what the speaker plays (0: nothing) */
static uint8_t last;

static void next(uint8_t k)
{
    const uint8_t *p = cue[k];
    if (!p[0]) {
        state[k] = 0;
        return;
    }
    left[k] = p[0];
    divisor[k] = p[1] | (uint16_t)p[2] << 8;
    cue[k] = p + 3;
    state[k] = 1;
}

static void speaker(uint16_t d)
{
    if (d == sounded)
        return;
    if (d) {
        _disable();
        outp(0x43, 0xB6);               /* channel 2, lo/hi, mode 3 */
        outp(0x42, d & 255);
        outp(0x42, d >> 8);
        if (!sounded)
            outp(0x61, inp(0x61) | 3);
        _enable();
    } else {
        _disable();
        outp(0x61, inp(0x61) & 0xFC);
        _enable();
    }
    sounded = d;
}

void snd_init(void)
{
    last = (uint8_t)frame_count;
}

void snd_cue(uint8_t id)
{
    uint8_t k = id < SND_DEAL || id > SND_OVER;
    cue[k] = spk_cue[id];
    state[k] = 2;                       /* (a step one jiffy long is then a whole one) */
}

void snd_stop(void)
{
    state[0] = state[1] = 0;
    speaker(0);
}

/* the jiffies since the last call (a late pass makes up eight at most) */
void snd_tick(void)
{
    uint8_t now = (uint8_t)*(volatile uint16_t *)&frame_count, n = now - last, k;
    last = now;
    if (n > 8)
        n = 8;
    for (; n; --n)
        for (k = 0; k < 2; ++k)
            if (state[k] == 1 && !--left[k])
                next(k);
    for (k = 0; k < 2; ++k)
        if (state[k] == 2)
            next(k);
    speaker(state[0] == 1 ? divisor[0] : state[1] == 1 ? divisor[1] : 0);
}

void snd_off(void)
{
    snd_stop();
}
