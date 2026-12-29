/*
 * sound.c -- FujiAcro's sounds on the CoCo: steps of tools/coco/mksfx.py's
 * (the Atari's sounds) on two voices of a mixer that runs in the CPU's idle
 * time, frame_wait's wait for the jiffy's end (snda.asm). Voice 0 is the
 * game's, voice 1 the talk's and the clock's. A step is a jiffy at a time
 * (snd_tick: a pass's jiffies, 8 at most, so a late pass keeps the lengths).
 */
#include "cocoplat.h"
#include "plat.h"
#include "sound.h"

extern const uint8_t *const sx_tab[];   /* gen/coco/sfx.asm */

/* the engine */
void eng_init(void);
void eng_voice(uint8_t v, uint16_t units, uint8_t lvl, uint8_t noise);   /* lvl 0: quiet */
void eng_gate(uint8_t go);
void eng_play(uint8_t seen);            /* sounds until the jiffy is over */

static const uint8_t *fx_p[2];          /* each voice's next step (0: none) */
static uint8_t fx_left[2];
static uint8_t fx_new[2];               /* begun since the last tick: that tick is not counted */
static uint8_t on;
static uint8_t last;                    /* frame_count's low byte at the last tick */

/* voice k's next step */
static void fx_next(uint8_t k)
{
    const uint8_t *p = fx_p[k];
    if (!p[0]) {
        fx_p[k] = 0;
        eng_voice(k, 0, 0, 0);
        return;
    }
    fx_left[k] = p[0];
    fx_p[k] = p + 5;
#ifdef COCO3
    /* (twice the clock, twice the samples a second: half the step) */
    eng_voice(k, ((uint16_t)p[3] << 8 | p[4]) >> 1, p[1], p[2]);
#else
    eng_voice(k, (uint16_t)p[3] << 8 | p[4], p[1], p[2]);
#endif
}

void snd_cue(uint8_t id)
{
    uint8_t k = id < SND_DEAL || id > SND_OVER;
    if (!on)
        return;
    fx_p[k] = sx_tab[id];
    fx_new[k] = 1;              /* (a sound one jiffy long, a tick, would end before it was heard) */
    fx_next(k);
}

uint8_t snd_busy(void)
{
    return fx_p[0] || fx_p[1];
}

void snd_stop(void)
{
    fx_p[0] = fx_p[1] = 0;
    eng_voice(0, 0, 0, 0);
    eng_voice(1, 0, 0, 0);
}

/* once a pass: a jiffy of the sound for each that passed */
void snd_tick(void)
{
    uint8_t k, i, n = (uint8_t)((uint8_t)frame_count - last);
    last = (uint8_t)frame_count;
    if (n > 8)
        n = 8;
    if (!on)
        return;
    for (k = 0; k < 2; ++k) {
        if (fx_new[k]) {
            fx_new[k] = 0;
            continue;
        }
        for (i = n; i && fx_p[k]; --i)
            if (!--fx_left[k])
                fx_next(k);
    }
}

/* the wait for the end of jiffy seen (frame_wait), sounding meanwhile */
void snd_idle(uint8_t seen)
{
    eng_play(seen);
}

/* the bit-banger's DriveWire turns the sound off (nstrans.c) */
void snd_gate(uint8_t go)
{
    eng_gate(go && on);
}

void snd_init(void)
{
    eng_init();
    on = 1;
    last = (uint8_t)frame_count;
    snd_gate(1);
}
