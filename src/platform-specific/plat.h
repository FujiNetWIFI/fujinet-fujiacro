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
#ifdef _CMOC_VERSION_
#ifdef COCO3
#define PLAT_ID   PLAT_COCO3
#else
#define PLAT_ID   PLAT_COCO
#endif
#define PLAT_CAPS 0
#endif
#ifdef PLAT_IS_ADAM
#define PLAT_ID   PLAT_ADAM
#define PLAT_CAPS 0
#define PLAT_QUITS
#endif
#ifdef PLAT_IS_ZX
#define PLAT_ID   PLAT_ZXSPECTRUM
#define PLAT_CAPS 0
#define PLAT_QUITS
#endif
#ifdef __H89__
#define PLAT_ID   PLAT_H89
#define PLAT_CAPS 0
#define PLAT_QUITS
#endif
#ifdef __MSDOS__
#define PLAT_ID   PLAT_MSDOS
#define PLAT_CAPS 0
#define PLAT_QUITS
#endif
#ifdef __APPLE2__
#define PLAT_ID   PLAT_APPLE2
extern uint8_t plat_caps;       /* a II+ has no small letters */
#define PLAT_CAPS plat_caps
#define PLAT_QUITS              /* there is a system to go back to: ESC at the title */
#endif

#endif
