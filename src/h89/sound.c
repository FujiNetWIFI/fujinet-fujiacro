/*
 * sound.c -- the H89's one sound: the H19's bell, a fixed beep. It rings
 * for a phase of the game and for what it says to you alone, at most every
 * RING_GAP jiffies. f1 (input.c) turns it off and on.
 */
#include "sound.h"
#include "plat.h"
#include "h19.h"
#include "h89.h"

#define RING_GAP 30

static uint8_t muted;
static uint16_t rung;

void snd_init(void)
{
}

void snd_toggle_mute(void)
{
    muted ^= 1;
    if (!muted)
        h19_bell();
}

void snd_cue(uint8_t id)
{
    if (id < SND_NOTE || id > SND_OVER)
        return;
    if (muted || (uint16_t)(frame_count - rung) < RING_GAP)
        return;
    rung = frame_count;
    h19_bell();
}

void snd_stop(void)
{
}
