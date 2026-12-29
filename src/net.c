/*
 * net.c -- the stream protocol (docs/PROTOCOL.md) over the link
 * (nstrans.h). The STATE comes as patches to a staged copy, then a commit;
 * the chat as rows, numbered, which go to play.c as they come. We report
 * what we took from the ring (credit), so it never sends more than the ring
 * holds. From FujiNet Golf's.
 */
#include <string.h>
#include "acro.h"
#include "nstrans.h"
#include "plat.h"
#include "scr.h"
#include "input.h"

#define PING_EVERY 150          /* quiet frames between keepalives (each is answered) */
#define DEAD_AFTER 480          /* frames without a frame: the link is gone (FujiNet does not say) */
#define ASK_AGAIN  60           /* HELLO or an action unanswered: again */
#define RESYNC_GAP 30           /* frames between RESYNCs */
#define QUIET_SAY  60           /* frames of silence before a quiet credit (and every 256 after) */

uint8_t st[STATE_LEN];
static uint8_t stage[STATE_LEN];
uint8_t rooms[MAX_ROOMS][ROOM_REC];
uint8_t net_err, net_heard;
uint8_t net_resyncs;            /* (for the rigs: how often a frame was lost) */
uint8_t net_resent;             /* (...and an action sent again) */

static uint8_t link, joined, seq, credited, resync_hold, resync_owed;
static uint8_t room_n, room_have;
static uint16_t quiet, q_ping;
static uint8_t q_ask;
static uint16_t row_next;
static uint8_t row_deaf;        /* a HELLO or an R is out: rows are ignored till the count begins again */
static uint8_t my_id[2];

static uint8_t raw[SAY_LEN + 8];
static uint8_t act[SAY_LEN + 3], act_n, act_wait;       /* the action not acknowledged yet (act_n 0: none) */

/* a + b, mod 255, with no division (256 is 1, mod 255) */
static uint8_t add255(uint8_t a, uint8_t b)
{
    a += b;
    if (a < b)
        ++a;
    return a == 255 ? 0 : a;
}

/* A frame: COBS of type, payload, Fletcher-16; then 0. */
static void send(uint8_t type, const uint8_t *p, uint8_t n)
{
    uint8_t s1 = 0, s2 = 0, i, from = 0;
    raw[0] = type;
    memcpy(raw + 1, p, n);
    ++n;
    for (i = 0; i < n; ++i) {
        s1 = add255(s1, raw[i]);
        s2 = add255(s2, s1);
    }
    raw[n++] = s1;
    raw[n++] = s2;
    for (i = 0; i <= n; ++i) {
        if (i == n || raw[i] == 0) {
            nst_put(i - from + 1);
            for (; from < i; ++from)
                nst_put(raw[from]);
            ++from;
        }
    }
    nst_put(0);
}

static void send_credit(void)
{
    credited = nst_taken;
    send(SC_CREDIT, &credited, 1);
}

/* something was lost: the STATE whole, and the chat from the row we lack */
static void resync(void)
{
    uint8_t r[3];
    resync_owed = 1;
    if (resync_hold || !joined)
        return;
    r[0] = credited = nst_taken;
    r[1] = (uint8_t)row_next;
    r[2] = row_next >> 8;
    row_deaf = 1;
    send(SC_RESYNC, r, 3);
    ++net_resyncs;
    resync_hold = RESYNC_GAP;
    resync_owed = 0;
}

uint8_t net_open(void)
{
    if (link)
        return 1;
    joined = 0;
    credited = 0;
    resync_hold = resync_owed = 0;
    quiet = q_ping = q_ask = 0;
    link = nst_open(srv_host, srv_port);
    return link;
}

static void hello_frame(void)
{
    static uint8_t h[HELLO_LEN];
    while (!my_id[0]) {                 /* made up once: a redial is known by it */
        my_id[0] = plat_rand();
        my_id[1] = plat_rand() ^ (uint8_t)frame_count;
    }
    memset(h, 0, sizeof(h));
    h[H_VERSION] = PROTO_VERSION;
    memcpy(h + H_ROOM, srv_table, strlen(srv_table));
    memcpy(h + H_NAME, my_name, strlen(my_name));
    h[H_ID] = my_id[0];
    h[H_ID + 1] = my_id[1];
    h[H_COLS] = CHAT_COLS;
    h[H_HIST] = CHAT_HIST;
    h[H_CAPS] = PLAT_CAPS;
    h[H_PLAT] = PLAT_ID;
    send(SC_HELLO, h, sizeof(h));
}

void net_hello(void)
{
    joined = 1;
    net_heard = net_err = 0;
    quiet = q_ping = q_ask = 0;
    act_n = 0;
    row_next = 0;
    row_deaf = 1;
    memset(stage, 0, sizeof(stage));
    hello_frame();
}

static void drop(void)
{
    nst_close();
    link = joined = 0;
}

/* a row of chat: ours if it is the next */
static void row(const uint8_t *p, uint8_t n)
{
    uint16_t num = p[0] | W16(p[1]) << 8;
    int16_t ahead = (int16_t)(num - row_next);
    if (p[L_STYLE] & LINE_RESTART) {
        row_deaf = 0;
        if (ahead > 0) {                /* what was between is gone for good */
            row_next = num;
            ahead = 0;
        }
    }
    if (row_deaf || ahead < 0)          /* (a row we have) */
        return;
    if (ahead > 0) {
        resync();
        return;
    }
    ++row_next;
    play_row(p, n);
}

/* one frame, in nst_buf (n bytes: type, payload) */
static uint8_t frame(uint8_t n)
{
    uint8_t *p = nst_buf + 1;
    uint8_t i, off, len;
    switch (nst_buf[0]) {
    case CS_PATCH:                      /* (a STATE is under 256 bytes: the offset's high byte is 0) */
        for (i = 1; i + 3 <= n; i += len) {
            off = nst_buf[i];
            len = nst_buf[i + 2];
            i += 3;
            if (i + len > n || W16(off) + len > STATE_LEN)
                break;
            memcpy(stage + off, nst_buf + i, len);
        }
        break;
    case CS_COMMIT:
        if (joined) {
            memcpy(st, stage, STATE_LEN);
            net_heard = 1;
            if (p[0] && act_n && p[0] == act[0])
                act_n = 0;
            return NET_STATE;
        }
        break;
    case CS_ROOM:
        if (n >= 3 + ROOM_REC && p[0] < MAX_ROOMS) {
            memcpy(rooms[p[0]], p + 2, ROOM_REC);
            room_have |= 1 << p[0];
            room_n = p[1] > MAX_ROOMS ? MAX_ROOMS : p[1];
        }
        break;
    case CS_ERROR:
        net_err = p[0];
        return NET_ERROR;
    case CS_LINE:
        if (joined && n > LINE_HDR)
            row(p, n - 1);
        break;
    }
    return NET_NONE;
}

uint8_t net_poll(void)
{
    uint8_t n, r = NET_NONE, f;
    if (!link)
        return NET_LOST;
    if (nst_lost()) {
        drop();
        return NET_LOST;
    }
    if (resync_hold)
        --resync_hold;
    else if (resync_owed)
        resync();
    while ((n = nst_frame()) != 0) {
        quiet = q_ping = q_ask = 0;
        if (n == 255) {
            resync();
            continue;
        }
        f = frame(n);
        if (f == NET_STATE)
            r = f;
        else if (f == NET_ERROR) {
            r = f;
            break;
        }
        if ((uint8_t)(nst_taken - credited) >= 48)
            send_credit();
    }
    if ((uint8_t)(nst_taken - credited) >= 48)
        send_credit();
    if (nst_garbled())
        resync();
    ++quiet;
    /* Nothing for a second: say so. A byte lost on the way was counted by
     * the server and never by us; told the link is quiet, the server takes
     * our count for its own (or the window would stay that much smaller). */
    if ((uint8_t)quiet == QUIET_SAY) {
        uint8_t c[2];
        c[0] = credited = nst_taken;
        c[1] = CREDIT_QUIET;
        send(SC_CREDIT, c, 2);
    }
    if (++q_ping == PING_EVERY) {
        q_ping = 0;
        send(SC_PING, 0, 0);
    }
    if (++q_ask == ASK_AGAIN) {
        q_ask = 0;
        if (joined && !net_heard)
            hello_frame();
    }
    if (act_n && ++act_wait == ASK_AGAIN) {     /* it, or its answer, was lost */
        act_wait = 0;
        ++net_resent;
        send(SC_ACT, act, act_n);
    }
    if (quiet > DEAD_AFTER) {
        drop();
        return NET_LOST;
    }
    return r;
}

/* The room list (blocking): asked again until it comes. */
uint8_t net_rooms(void)
{
    uint16_t t;
    uint8_t want, again = 0;
    if (!net_open())
        return 0;
    room_n = 0xFF;
    room_have = 0;
    for (t = 0; t < 600; ++t) {
        if (!again) {
            again = ASK_AGAIN;
            send(SC_ROOMS, 0, 0);
        }
        --again;
        frame_wait();
        input_poll();
        if (net_poll() == NET_LOST)
            return 0;
        if (room_n != 0xFF) {
            want = (uint8_t)((W16(1) << room_n) - 1);
            if ((room_have & want) == want)
                return room_n;
        }
    }
    return 0;
}

uint8_t net_say(uint8_t turn, const char *text, uint8_t n)
{
    if (act_n)
        return 0;
    if (++seq == 0)
        seq = 1;
    act[0] = seq;
    act[1] = ACT_SAY;
    act[2] = turn;
    memcpy(act + 3, text, n);
    act_n = n + 3;
    act_wait = 0;
    send(SC_ACT, act, act_n);
    return 1;
}

void net_close(void)
{
    if (link) {
        if (joined)
            send(SC_BYE, 0, 0);
        drop();
    }
}
