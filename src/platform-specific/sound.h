/* sound.h -- what the game asks for; each platform makes its own of it. */
#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>

enum {
    SND_TICK,                   /* a menu's bar moves */
    SND_TALK,                   /* a row of chat */
    SND_NOTE,                   /* the game says something to you alone */
    SND_DEAL, SND_VOTE, SND_RESULT, SND_OVER,   /* the phases */
    SND_CLOCK,                  /* a second of the last ten */
    N_SOUNDS
};

void snd_init(void);
void snd_cue(uint8_t id);
void snd_stop(void);

#endif
