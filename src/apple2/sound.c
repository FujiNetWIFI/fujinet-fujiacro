/*
 * sound.c -- FujiAcro's sounds on the Apple II: snd.s plays them, on a
 * Mockingboard when there is one, else as clicks of the speaker.
 */
#include "sound.h"

void __fastcall__ snd_play(uint8_t n);  /* snd.s: sound n of its table, from 1 */
void snd_quiet(void);
void snd_setup(void);

void snd_init(void)
{
    snd_setup();
}

void snd_cue(uint8_t id)
{
    snd_play(id + 1);
}

void snd_stop(void)
{
    snd_quiet();
}
