/* atari.h -- where the Atari client keeps the chips and the screen
 * (acro.cfg; hw.inc is the assembly's copy). */
#ifndef ATARI_H
#define ATARI_H

#include <stdint.h>

#define TEXT_ADDR    0xB550     /* 24 rows of 40, inside one 4K page */
#define RTCLOK_ADDR  0x14
#define GTIA_PAL     (*(volatile uint8_t *)0xD014)
#define POKEY_RANDOM (*(volatile uint8_t *)0xD20A)

#endif
