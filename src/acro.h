/*
 * acro.h -- FujiAcro's client, platform neutral: the STATE the server
 * pushes (proto.h's layout), the rows of chat, the screens.
 */
#ifndef ACRO_H
#define ACRO_H

#include <stdint.h>
#include "proto.h"

#define NONE 0xFF

/* CMOC (the CoCo's compiler) works a byte and a byte out in a byte, where
 * C's rule is an int: W16 widens one of them first. */
#ifdef _CMOC_VERSION_
#define W16(x)      ((uint16_t)(x))
#else
#define W16(x)      (x)
#endif

extern uint8_t st[STATE_LEN];           /* the last whole STATE */

extern char my_name[NAME_LEN + 1];
extern char srv_host[61];
extern uint16_t srv_port;
extern char srv_table[ROOM_LEN + 1];

/* net.c */
enum { NET_NONE, NET_STATE, NET_ERROR, NET_LOST };
extern uint8_t rooms[MAX_ROOMS][ROOM_REC];
extern uint8_t net_err, net_heard;
uint8_t net_open(void);
void net_hello(void);
uint8_t net_poll(void);
uint8_t net_rooms(void);                /* count, 0: none or no answer */
uint8_t net_say(uint8_t turn, const char *text, uint8_t n);     /* 0: the last is not answered yet */
void net_close(void);

/* play.c: the screen the game is played on */
void play_reset(void);                  /* a room is asked for: nothing said yet */
void play_enter(void);                  /* ...and it let us in: draw it */
void play_state(void);                  /* a new STATE came */
void play_row(const uint8_t *p, uint8_t n);     /* a row of chat came (proto.h's LINE) */
uint8_t play_frame(void);               /* 1: leave */

/* menus.c */
void title(void);
void name_entry(void);
uint8_t room_list(void);                /* 1: srv_table picked */
void message(const char *a, const char *b, uint8_t frames);
void centre(uint8_t row, uint8_t ink, const char *s);
void text(uint8_t row, uint8_t col, uint8_t ink, const char *s);
char *numstr(char *out, uint16_t v);    /* returns the end */
char *add(char *p, const char *s);

/* appkey.c */
void appkey_load(void);
void appkey_save_name(void);
void appkey_save_room(void);
void appkey_clear_room(void);

#endif
