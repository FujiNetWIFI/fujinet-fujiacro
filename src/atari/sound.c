/*
 * sound.c -- FujiAcro's sounds as POKEY steps (snd.s): AUDF, AUDC, frames.
 * AUDF at the 64 kHz clock: 63921 / (2 (N + 1)) Hz. AUDC: $A0 a pure tone,
 * $80 noise, $C0 a buzz; the low nibble the volume. Two slots only: netstream
 * clocks the serial port with POKEY's voices 3 and 4. Slot 0 is the game's,
 * slot 1 the talk's and the clock's.
 */
#include <string.h>
#include "atari.h"
#include "sound.h"

extern uint8_t snd_ptr[8];
#pragma zpsym("snd_ptr")
extern uint8_t snd_left[8], snd_c[8], snd_pal;

#define END 0, 0, 0

static const uint8_t s_tick[]   = { 60, 0xA6, 1, END };
static const uint8_t s_talk[]   = { 45, 0xA4, 1, 40, 0xA2, 1, END };
static const uint8_t s_note[]   = { 80, 0xA6, 3, 107, 0xA6, 4, END };
static const uint8_t s_deal[]   = { 121, 0xA8, 4, 96, 0xA9, 4, 80, 0xAA, 4, 60, 0xAB, 8, 60, 0xA6, 4, 60, 0xA3, 4, END };
static const uint8_t s_vote[]   = { 60, 0xAA, 5, 80, 0xAA, 5, 60, 0xAA, 8, 60, 0xA5, 4, END };
static const uint8_t s_result[] = { 80, 0xAA, 6, 64, 0xAA, 6, 53, 0xAA, 6, 40, 0xAC, 10, 40, 0xA7, 6, 40, 0xA3, 4, END };
static const uint8_t s_over[]   = { 121, 0xAA, 6, 121, 0xAA, 3, 121, 0xAA, 3, 90, 0xAC, 12, 80, 0xAA, 6, 71, 0xAA, 6,
                                    60, 0xAC, 20, 60, 0xA8, 8, 60, 0xA4, 8, END };
static const uint8_t s_clock[]  = { 30, 0xA5, 1, 60, 0xA3, 1, END };

static const uint8_t *const cue[N_SOUNDS] = { s_tick, s_talk, s_note, s_deal, s_vote, s_result, s_over, s_clock };

void snd_init(void)
{
    memset(snd_c, 0, 8);
    snd_pal = (GTIA_PAL & 0x0E) == 0;
}

void snd_cue(uint8_t id)
{
    uint8_t x = id >= SND_DEAL && id <= SND_OVER ? 0 : 2;
    const uint8_t *s = cue[id];
    snd_ptr[x + 1] = 0;                 /* the VBI leaves it alone meanwhile */
    snd_left[x] = 0;
    snd_ptr[x] = (uint8_t)(uint16_t)s;
    snd_ptr[x + 1] = (uint16_t)s >> 8;
}

void snd_stop(void)
{
    snd_ptr[1] = snd_ptr[3] = 0;
}
