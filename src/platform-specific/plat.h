/* plat.h -- start-up, the 60 Hz jiffy clock, randomness, and what the
 * machine is. */
#ifndef PLAT_H
#define PLAT_H

#include <stdint.h>

void plat_init(void);
void plat_quit(void);

/* Jiffies since boot (60 a second; a 50 Hz machine counts every fifth twice). */
extern uint16_t frame_count;
void frame_wait(void);          /* until the next one */
uint8_t plat_rand(void);

#ifdef __ATARI__
#define PLAT_ID   PLAT_ATARI
#define PLAT_CAPS 0
#endif

#endif
