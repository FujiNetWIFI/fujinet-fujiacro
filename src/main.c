/*
 * main.c -- FujiAcro: write a phrase for the letters, vote for the best.
 *
 * The appkeys (the lobby's, or our own from last time) say who we are and
 * which room; without them, the title, the name and the list of rooms.
 * Leaving a room goes back to the rooms.
 */
#include "acro.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

#define JOIN_WAIT 900           /* frames for the first STATE before giving up */

/* Play in srv_table. tries: how often to dial for it without an answer. 1:
 * come back to it (the link dropped); 0: we left, or it would not have us. */
static uint8_t play_room(uint8_t tries)
{
    uint8_t r, shown = 0;
    uint16_t t = 0;

    message("Joining", srv_table, 1);
    if (!net_open()) {
        message("No answer from", srv_host, 0);
        return 0;
    }
    play_reset();
    net_hello();
    for (;;) {
        frame_wait();
        input_poll();
        if (!shown && net_heard) {      
            shown = 1;
            play_enter();
        }
        r = net_poll();
        if (r == NET_ERROR) {
            net_close();
            message("The server said no:", net_err == ERR_NO_ROOM ? "there is no such room" : "update FujiAcro", 0);
            return 0;
        }
        if (r == NET_LOST) {
            if (!shown && --tries == 0) {
                message("No answer from", srv_host, 0);
                return 0;
            }
            if (!shown) {               /* (once more, from the top) */
                if (!net_open())
                    continue;
                play_reset();
                net_hello();
                t = 0;
                continue;
            }
            message("Connection lost", "Trying again", 120);
            return 1;
        }
        if (!shown) {
            if (++t > JOIN_WAIT || input_key() == KEY_ESC) {
                net_close();
                message("No answer from", srv_host, 0);
                return 0;
            }
            continue;
        }
        if (r == NET_STATE)
            play_state();
        if (play_frame()) {
            net_close();
            return 0;
        }
    }
}

int main(void)
{
    uint8_t tries;
    plat_init();
    appkey_load();
    if (!my_name[0] || !srv_table[0]) {
        title();
        if (!my_name[0]) {
            name_entry();
            appkey_save_name();
        }
    }
    for (;;) {
        while (!srv_table[0]) {
            if (room_list()) {
                net_close();
                appkey_save_room();
            } else {                    /* no rooms, or ESC: the title */
                net_close();
                title();
            }
        }
        tries = 1;
        while (play_room(tries))        /* cut off: a while longer */
            tries = 5;
        appkey_clear_room();            /* left, or not let in */
    }
}
