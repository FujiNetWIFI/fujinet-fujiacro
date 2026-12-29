/*
 * bench.c -- for the rigs only (XFLAGS=-DBENCH; tools/dossim/86box.sh,
 * isa.sh): how long the screen takes on a machine of the right speed, then a
 * game played by itself against the bots. What it finds goes to
 * A:\STATS.TXT, once after the screens and again at every result.
 */
#ifdef BENCH
#include <string.h>
#include <dos.h>
#include <fcntl.h>
#include "acro.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "msdos.h"

extern uint16_t plat_late;
extern uint8_t net_resyncs, net_resent, fb_cnt[4], inp_hook_key;
extern volatile uint8_t fb_ovr;
#pragma aux fb_ovr "_*"

static uint16_t t_draw, t_row, t_key, t_page;
static uint16_t passes[5];              /* of 1, 2, 3-4, 5-10 and more jiffies */
static uint16_t worst;
static char out[700];

static uint16_t now(void)
{
    return *(volatile uint16_t *)&frame_count;
}

static char *line(char *p, const char *what, uint16_t v)
{
    p = add(p, what);
    *p++ = ' ';
    p = numstr(p, v);
    return add(p, "\r\n");
}

static void report(void)
{
    char *p = out;
    unsigned n;
    int h;
    p = line(p, "whole screen, jiffies x 10:", t_draw);
    p = line(p, "a row of chat, jiffies x 10:", t_row);
    p = line(p, "a key typed, jiffies x 10:", t_key);
    p = line(p, "a page back, jiffies x 10:", t_page);
    p = line(p, "round:", st[O_ROUND]);
    p = line(p, "phase:", st[O_PHASE]);
    p = line(p, "passes of 1 jiffy:", passes[0]);
    p = line(p, "2:", passes[1]);
    p = line(p, "3-4:", passes[2]);
    p = line(p, "5-10:", passes[3]);
    p = line(p, "more:", passes[4]);
    p = line(p, "longest:", worst);
    p = line(p, "resyncs:", net_resyncs);
    p = line(p, "actions again:", net_resent);
    p = line(p, "replies bad:", fb_cnt[0]);
    p = line(p, "never came:", fb_cnt[1]);
    p = line(p, "reads lost:", fb_cnt[3]);
    p = line(p, "UART lost:", fb_ovr);
    if (_dos_creat("A:\\STATS.TXT", _A_NORMAL, &h))
        return;
    _dos_write(h, out, (unsigned)(p - out), &n);
    _dos_close(h);
}

/* rows of chat of 60 letters, no two alike */
static void a_row(uint8_t k)
{
    static uint8_t r[LINE_HDR + 60];
    uint8_t i;
    memset(r, 0, LINE_HDR);
    r[L_STYLE] = k & 3;
    r[L_LEAD] = 6;
    for (i = 0; i < 60; ++i)
        r[LINE_HDR + i] = 'A' + ((i * 7 + k * 5) & 31);
    play_row(r, sizeof(r));
}

void bench_screen(void)
{
    uint16_t t;
    uint8_t k;
    memset(st, 0, STATE_LEN);
    st[O_PHASE] = PH_WRITE;
    st[O_NLET] = 5;
    memcpy(st + O_LETTERS, "INVBS", 5);
    play_reset();
    play_enter();
    scr_flush();
    for (k = 0; k < 50; ++k)
        a_row(k);
    scr_flush();
    t = now();
    for (k = 0; k < 40; ++k) {
        a_row(k);
        scr_flush();
    }
    t_row = (now() - t) / 4;
    t = now();
    for (k = 0; k < 40; ++k) {
        inp_hook_key = 'I';
        input_poll();
        play_frame();
        scr_flush();
    }
    t_key = (now() - t) / 4;
    t = now();
    for (k = 0; k < 10; ++k) {
        inp_hook_key = k & 1 ? KEY_DOWN : KEY_UP;
        input_poll();
        play_frame();
        scr_flush();
    }
    t_page = now() - t;
    t = now();
    for (k = 0; k < 10; ++k) {
        scr_begin();
        scr_flush();
        play_enter();
        scr_flush();
    }
    t_draw = (now() - t) / 2;
    play_reset();
    memset(st, 0, STATE_LEN);
    scr_begin();
    report();
}

/* the player: a letter every fourth pass */
uint8_t bench_key(void)
{
    static const char *const words[] = { "Angry", "Bears", "Can", "Dance", "Every", "Friday", "Giggling",
        "Happily", "In", "Jazz", "Kilts", "Long", "Moonlit", "Nights", "Over", "Purple", "Quiet", "Rivers",
        "Singing", "To", "Unusual", "Violins", "With", "Xylophone", "Yodeling", "Zebras" };
    static char text[SAY_LEN + 1];
    static uint8_t at, rest, turn = 0xFF;
    static uint16_t last;
    uint16_t d = now() - last;
    uint8_t i;
    char *p;
    last += d;
    if (!net_heard)
        return 0;
    ++passes[d < 2 ? 0 : d == 2 ? 1 : d < 5 ? 2 : d < 11 ? 3 : 4];
    if (d > worst)
        worst = d;
    if (st[O_TURN] != turn) {
        turn = st[O_TURN];
        at = 0;
        text[0] = 0;
        if (st[O_PHASE] == PH_WAIT)
            strcpy(text, "/start\r");
        else if (st[O_PHASE] == PH_VOTE)
            strcpy(text, "1\r2\r");
        else if (st[O_PHASE] == PH_WRITE) {
            p = text;
            for (i = 0; i < st[O_NLET]; ++i) {
                p = add(p, words[st[O_LETTERS + i] - 'A']);
                p = add(p, i + 1 == st[O_NLET] ? "\r" : " ");
            }
        } else {
            report();
            last = now();
        }
        rest = 60;
    }
    if (rest) {
        --rest;
        return 0;
    }
    rest = 3;
    return text[at] ? text[at++] : 0;
}
#endif
