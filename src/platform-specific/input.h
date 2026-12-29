/* input.h -- the keyboard, and a joystick where there is one. */
#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

#define KEY_NONE   0
#define KEY_BACK   8
#define KEY_RETURN 13
#define KEY_ESC    27
#define KEY_UP     28           /* (the arrows, or the stick) */
#define KEY_DOWN   29

#ifdef _CMOC_VERSION_
#define TXT_ESC    "BREAK"
#define TXT_RETURN "ENTER"
#ifdef COCO3
#define TXT_TITLE  "CLEAR: colors for the other monitor"
#endif
#elif defined(PLAT_IS_ADAM)
#define TXT_ESC    "ESC"
#define TXT_RETURN "RETURN"
#define TXT_QUIT   "ESC goes to CONFIG"
#elif defined(PLAT_IS_ZX)
#define TXT_ESC    "BREAK"
#define TXT_RETURN "ENTER"
#define TXT_QUIT   "BREAK goes to CONFIG"
#elif defined(__MSDOS__)
#define TXT_ESC    "ESC"
#define TXT_RETURN "ENTER"
#define TXT_QUIT   "ESC goes to the FujiNet lobby"
#else
#define TXT_ESC    "ESC"
#define TXT_RETURN "RETURN"
#endif
#ifndef TXT_QUIT
#define TXT_QUIT   TXT_ESC " quits"
#endif
#ifdef __APPLE2__
#define TXT_PICK   "Arrows, then " TXT_RETURN
#else
#define TXT_PICK   "Up and down, then " TXT_RETURN
#endif

void input_init(void);
void input_poll(void);          /* once a frame: what was typed goes in a queue */
uint8_t input_key(void);        /* the next key: ASCII or KEY_*, KEY_NONE: none */

/* Test hook: a key put here is typed. */
extern uint8_t inp_hook_key;

#endif
