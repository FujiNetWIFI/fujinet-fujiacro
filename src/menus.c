/*
 * menus.c -- the title, the name and the room list, and the little things
 * every screen uses: text, messages, numbers.
 */
#include <string.h>
#include "acro.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

void text(uint8_t row, uint8_t col, uint8_t ink, const char *s)
{
    scr_put(row, col, ink, s, (uint8_t)strlen(s));
}

void centre(uint8_t row, uint8_t ink, const char *s)
{
    text(row, (uint8_t)(SCR_COLS - strlen(s)) / 2, ink, s);
}

char *add(char *p, const char *s)
{
    while (*s)
        *p++ = *s++;
    *p = 0;
    return p;
}

/* v in decimal at out; returns the end (a 0 there) */
char *numstr(char *out, uint16_t v)
{
    char b[6], *q = b + 5;
    *q = 0;
    do {
        *--q = '0' + v % 10;
        v /= 10;
    } while (v);
    return add(out, q);
}

/* the next key, KEY_NONE when none has come: a frame passes */
static uint8_t key(void)
{
    frame_wait();
    input_poll();
    return input_key();
}

/* two lines; frames 0: until a key */
void message(const char *a, const char *b, uint8_t frames)
{
    uint8_t r;
    scr_begin();
    for (r = 9; r < 14; ++r)
        scr_row(r, PAL_SCORE);
    centre(10, INK_TEXT, a);
    centre(12, INK_TEXT, b);
    scr_show();
    if (!frames)
        while (key() == KEY_NONE)
            ;
    else
        while (frames--)
            key();
}

void title(void)
{
    uint8_t r;
    scr_begin();
    for (r = 2; r < 7; ++r)
        scr_row(r, PAL_TITLE);
    centre(3, INK_TEXT, "F U J I A C R O");
    centre(5, INK_TEXT, "the acronym game");
    scr_row(9, PAL_DEAL);
    centre(9, INK_TEXT, "R A C E");
    centre(11, INK_TEXT, "Raccoons Ate Couch Entirely");
    centre(14, INK_TEXT, "Write a phrase for the letters.");
    centre(15, INK_TEXT, "Vote for the best one.");
    centre(16, INK_TEXT, "Talk about it all the while.");
    scr_row(20, PAL_HILITE);
    centre(20, INK_TEXT, "Press " TXT_RETURN);
#ifdef TXT_TITLE
    centre(22, INK_HINT, TXT_TITLE);
#endif
#ifdef PLAT_QUITS
    centre(22, INK_TEXT, TXT_QUIT);
#endif
    scr_show();
    while ((r = key()) == KEY_NONE)
        ;
#ifdef PLAT_QUITS
    if (r == KEY_ESC)
        plat_quit();
#endif
    snd_cue(SND_DEAL);
}

void name_entry(void)
{
    uint8_t n = 0, k;
    scr_begin();
    scr_row(7, PAL_TITLE);
    centre(7, INK_TEXT, "What do they call you?");
#if SCR_COLS < 40
    centre(15, INK_TEXT, "Up to 8 letters or digits,");
    centre(16, INK_TEXT, "then " TXT_RETURN);
#else
    centre(15, INK_TEXT, "Up to 8 letters or digits, then " TXT_RETURN);
#endif
    scr_show();
    for (;;) {
        my_name[n] = 0;
        scr_row(11, PAL_INPUT);
        text(11, (SCR_COLS - NAME_LEN) / 2, INK_TEXT, my_name);
        scr_put(11, (SCR_COLS - NAME_LEN) / 2 + n, INK_TEXT, "_", 1);
        while ((k = key()) == KEY_NONE)
            ;
        if (k >= 'a' && k <= 'z')
            k -= 32;
        if (k == KEY_RETURN && n)
            break;
        if (k == KEY_BACK && n)
            --n;
        else if (n < NAME_LEN && ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9')))
            my_name[n++] = k;
    }
}

#if SCR_COLS < 40
#define ROOM_COL 1
#define HERE_COL 13
#define HERE_GAP " "
#else
#define ROOM_COL (SCR_COLS >= 80 ? 20 : 2)
#define HERE_COL 14
#define HERE_GAP "  "
#endif

/* The server's rooms: pick one. 1: srv_table is it; 0: none, or ESC. */
uint8_t room_list(void)
{
    static const char *const phase[] = { "waiting", "round ", "round ", "round ", "finishing" };
    uint8_t n, i, cur = 0, k, drawn;
    char line[SCR_COLS + 1], *p;
    message("Asking for the rooms", srv_host, 1);
    n = net_rooms();
    if (!n) {
        message("No answer from", srv_host, 0);
        return 0;
    }
    scr_begin();
    scr_row(1, PAL_TITLE);
    centre(1, INK_TEXT, "FujiAcro: the rooms");
    text(4, ROOM_COL, INK_HINT, "Room");
    text(4, ROOM_COL + HERE_COL, INK_HINT, "Here");
    centre(18, INK_TEXT, TXT_PICK);
    centre(19, INK_TEXT, TXT_ESC " goes back");
    scr_show();
    for (;;) {
        for (i = 0; i < n; ++i) {
            const uint8_t *r = rooms[i];
            memset(line, ' ', HERE_COL);
            for (k = 0; k < 12 && r[8 + k]; ++k)
                line[k] = r[8 + k];
            p = numstr(line + HERE_COL, r[20]);
            p = add(p, " of ");
            p = numstr(p, r[21]);
            p = add(p, HERE_GAP);
            k = r[22] < 5 ? r[22] : 0;
            p = add(p, phase[k]);
            if (k >= PH_WRITE && k <= PH_RESULT)
                numstr(p, r[23]);
            scr_row(6 + i, i == cur ? PAL_HILITE : PAL_CHAT);
            text(6 + i, ROOM_COL, INK_TEXT, line);
        }
        drawn = cur;
        do {
            k = key();
            if (net_poll() == NET_LOST || k == KEY_ESC)
                return 0;
            if (k == KEY_RETURN) {
                for (k = 0; k < ROOM_LEN && rooms[cur][k]; ++k)
                    srv_table[k] = rooms[cur][k];
                srv_table[k] = 0;
                return 1;
            }
            if ((k == KEY_UP || k == KEY_BACK) && cur)
                --cur;
            if (k == KEY_DOWN && cur + 1 < n)
                ++cur;
        } while (cur == drawn);
        snd_cue(SND_TICK);
    }
}
