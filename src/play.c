/*
 * play.c -- the screen FujiAcro is played on: the letters and the clock,
 * the scores, the chat, a line to type on. server/internal/screen is the
 * same screen in Go; the rigs hold this one to it.
 */
#include <string.h>
#include "acro.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

#define LEAVE_FOR 180           /* frames ESC waits for its second press */
#define PAGE (CHAT_ROWS / 2)

/* a row of chat as kept */
struct crow {
    uint8_t style, seat, lead, n;
    char s[CHAT_COLS];
};
#if defined(__CC65__) && defined(__ATARI__)
#pragma bss-name (push, "HIGH")
#endif
static struct crow chat[CHAT_KEEP];
#if defined(__CC65__) && defined(__ATARI__)
#pragma bss-name (pop)
#endif
static uint8_t chat_n, chat_at;         /* how many, and where the next goes */
uint8_t chat_back;                      /* rows scrolled up */
static uint8_t on;                      /* the screen is up */

static char typed[SAY_LEN + 1];
static uint8_t typed_n, typed_turn, sending, leaving;
static uint8_t shown_turn, shown_clock, shown_lit;
static uint8_t seats_shown[SEATS * SEAT_REC + 1];

static const char *const phase_word[] = { "Waiting", "Write", "Vote", "Results", "Game over" };
static const char *const hints[] = {
#if SCR_COLS >= 60
    "Chat, or /start to begin a game", "Your phrase for these letters (. first to chat)",
    "A number votes, anything else is chat", "Chat until the next letters", "Chat, or /start to begin a game",
#else
    "Chat, or /start", "Your phrase (. to chat)", "Number votes, words chat", "Chat", "Chat, or /start",
#endif
};

/* how many of the letters the words typed so far answer */
static uint8_t matched(void)
{
    uint8_t i, n = 0, in_word = 0;
    char c;
    for (i = 0; i < typed_n; ++i) {
        c = typed[i];
        if (c == ' ') {
            in_word = 0;
            continue;
        }
        if (in_word)
            continue;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (c < 'A' || c > 'Z')
            continue;
        in_word = 1;                    /* a word goes by its first letter */
        if (n >= st[O_NLET] || c != st[O_LETTERS + n])
            break;
        ++n;
    }
    return n;
}

static uint8_t lit(void)
{
    if (st[O_PHASE] != PH_WRITE)
        return 0;
    if (!typed_n)
        return st[O_MINE] ? st[O_NLET] : 0;
    return typed[0] == '.' ? 0 : matched();
}

static void letters(void)
{
    uint8_t i, col = 1;
    char b[2];
    b[1] = ' ';
    shown_lit = lit();
    for (i = 0; i < st[O_NLET]; ++i, col += 2) {
        b[0] = st[O_LETTERS + i];
        scr_put(0, col, i < shown_lit ? INK_LIT : INK_LETTER, b, 2);
    }
}

static void head(void)
{
    char b[16], *p = b;
    uint8_t i, n = 0, secs = st[O_CLOCK];
    scr_open(0, PAL_HEAD);
    if (st[O_NLET])
        letters();
    else
        text(0, 1, INK_TEXT, "FujiAcro");
#if SCR_COLS >= 80
    if (st[O_ROUND]) {
        text(0, 18, INK_TEXT, "Round");
        numstr(b, st[O_ROUND]);
        text(0, 24, INK_TEXT, b);
    }
    text(0, 28, INK_TEXT, phase_word[st[O_PHASE]]);
    text(0, 54, INK_TEXT, "First to");
    numstr(b, st[O_GOAL]);
    text(0, 63, INK_TEXT, b);
#else
    text(0, 17, INK_TEXT, phase_word[st[O_PHASE]]);
#endif
    if (st[O_PHASE] == PH_WRITE || st[O_PHASE] == PH_VOTE) {
        for (i = 0; i < SEATS; ++i)
            if (st[O_SEATS + i * SEAT_REC + S_FLAGS] & SF_CONN)
                ++n;
        p = numstr(p, st[O_PHASE] == PH_WRITE ? st[O_IN] : st[O_VOTES]);
#if SCR_COLS >= 80
        p = add(p, " of ");
#else
        *p++ = '/';
#endif
        p = numstr(p, n);
        add(p, st[O_PHASE] == PH_WRITE ? " in" : " voted");
#if SCR_COLS >= 80
        text(0, 39, INK_TEXT, b);
#elif SCR_COLS >= 40
        text(0, 24, INK_TEXT, b);
#endif
    }
    if (secs) {
        i = 0;
        b[0] = '0';
        while (secs >= 60) {
            secs -= 60;
            ++b[0];
        }
        while (secs >= 10) {
            secs -= 10;
            ++i;
        }
        b[1] = ':';
        b[2] = '0' + i;
        b[3] = '0' + secs;
        scr_put(0, SCR_COLS - 5, st[O_CLOCK] <= 10 ? INK_LATE : INK_TEXT, b, 4);
    }
    scr_close();
}

/* the seats taken, the best score first; 0xFF: nothing changed */
static uint8_t by[SEATS];

static uint8_t ranked(void)
{
    uint8_t n = 0, i, j;
    const uint8_t *r = st + O_SEATS;
    if (memcmp(seats_shown, r, SEATS * SEAT_REC) == 0 && seats_shown[SEATS * SEAT_REC] == st[O_SEAT])
        return 0xFF;
    memcpy(seats_shown, r, SEATS * SEAT_REC);
    seats_shown[SEATS * SEAT_REC] = st[O_SEAT];
    for (i = 0; i < SEATS; ++i, r += SEAT_REC) {
        if (!(r[S_FLAGS] & SF_USED))
            continue;
        for (j = n; j && st[O_SEATS + by[j - 1] * SEAT_REC + S_SCORE] < r[S_SCORE]; --j)
            by[j] = by[j - 1];
        by[j] = i;
        ++n;
    }
    return n;
}

#if SIDE
/* the scores down the side, the best first; a star: that one is done */
static void scores(void)
{
    char b[16];
    const uint8_t *r;
    uint8_t n = ranked(), i, k, s;
    if (n == 0xFF)
        return;
    text(1, CHAT_COLS + 2, INK_ME, "Scores");
    for (i = 0; i < SEATS; ++i) {
        memset(b, ' ', 14);
        s = i < n ? by[i] : 0;
        if (i < n) {
            r = st + O_SEATS + s * SEAT_REC;
            if (r[S_FLAGS] & SF_DONE)
                b[0] = '*';
            for (k = 0; k < NAME_LEN && r[S_NAME + k]; ++k)
                b[1 + k] = r[S_NAME + k];
            k = r[S_SCORE] >= 100 ? 11 : r[S_SCORE] >= 10 ? 12 : 13;
            numstr(b + k, r[S_SCORE]);
        }
        scr_put(3 + i, CHAT_COLS + 2, INK_SEAT + s, b, 11);
        scr_put(3 + i, CHAT_COLS + 13, s == st[O_SEAT] ? INK_ME : INK_TEXT, b + 11, 3);
    }
}
#else
/* "NAME 12" of a seat at b; returns its length */
static uint8_t score_str(uint8_t s, char *b)
{
    const uint8_t *r = st + O_SEATS + s * SEAT_REC;
    char *p = b;
    uint8_t i;
    for (i = 0; i < NAME_LEN && r[S_NAME + i]; ++i)
        *p++ = r[S_NAME + i];
    *p++ = ' ';
    return (uint8_t)(numstr(p, r[S_SCORE]) - b);
}

static uint8_t put_score(uint8_t row, uint8_t col, uint8_t s)
{
    char b[14];
    uint8_t n = score_str(s, b), k = 0;
    while (b[k] != ' ')
        ++k;
    scr_put(row, col, INK_SEAT + s, b, k);
    scr_put(row, col + k, s == st[O_SEAT] ? INK_ME : INK_TEXT, b + k, n - k);
    return col + n + 2;
}

/* the scores, the best first, as many as fit; always ours */
static void scores(void)
{
    uint8_t n = ranked(), i, s, row = 1, col = 1, len, mine = 0, me = st[O_SEAT], seen = 0;
    char b[14];
    if (n == 0xFF)
        return;
    if (me < SEATS)
        mine = score_str(me, b);
    scr_open(1, PAL_SCORE);
    for (i = 0; i < n; ++i) {
        s = by[i];
        len = score_str(s, b);
        if (col + len > SCR_COLS) {
            if (row == SCORE_ROWS)
                break;
            scr_close();
            scr_open(++row, PAL_SCORE);
            col = 1;
        }
        if (s == me)
            seen = 1;
        else if (mine && !seen && row == SCORE_ROWS && col + len + 2 + mine > SCR_COLS) {
            put_score(row, col, me);    /* the last place there is: ours */
            break;
        }
        col = put_score(row, col, s);
    }
    scr_close();
    while (row < SCORE_ROWS)
        scr_row(++row, PAL_SCORE);
}
#endif

/* a row of chat, made (scr_close shows it) */
static void chat_make(uint8_t row, const struct crow *c)
{
    scr_open(row, c->style);
    if (c->lead)
        scr_put(row, 0, c->style == ST_ENTRY ? INK_NUMBER : c->seat < SEATS ? INK_SEAT + c->seat : INK_TEXT, c->s, c->lead);
    scr_put(row, c->lead, INK_TEXT, c->s + c->lead, c->n - c->lead);
}

static void more(void)
{
    if (chat_back)
        scr_put(CHAT_TOP + CHAT_ROWS - 1, CHAT_COLS - 1, INK_ME, "+", 1);
}

static void chat_all(void)
{
    uint8_t r = CHAT_ROWS, at = chat_at, left = chat_n - chat_back;
    uint8_t i;
    for (i = 0; i < chat_back; ++i)
        at = at ? at - 1 : CHAT_KEEP - 1;
    while (r--) {
        if (left) {
            --left;
            at = at ? at - 1 : CHAT_KEEP - 1;
            chat_make(CHAT_TOP + r, chat + at);
            scr_close();
        } else
            scr_row(CHAT_TOP + r, PAL_CHAT);
    }
    more();
}

void play_row(const uint8_t *p, uint8_t n)
{
    struct crow *c = chat + chat_at;
    c->style = p[L_STYLE] & ~LINE_RESTART;
    if (c->style >= N_STYLES)
        c->style = ST_CHAT;
    c->seat = p[L_SEAT];
    n -= LINE_HDR;
    c->n = n > CHAT_COLS ? CHAT_COLS : n;
    c->lead = p[L_LEAD] > c->n ? c->n : p[L_LEAD];
    memcpy(c->s, p + LINE_HDR, c->n);
    if (++chat_at == CHAT_KEEP)
        chat_at = 0;
    if (chat_n < CHAT_KEEP)
        ++chat_n;
    if (!on)
        return;
    if (chat_back) {                    /* looking back: what is on the screen stays */
        if (chat_back < chat_n - CHAT_ROWS)
            ++chat_back;
        else
            chat_all();
    } else {
        chat_make(CHAT_TOP + CHAT_ROWS - 1, c);
        scr_up(CHAT_TOP, CHAT_ROWS);
        scr_close();
    }
    if (c->lead && c->style == ST_CHAT)
        snd_cue(SND_TALK);
    else if (c->style == ST_NOTE && c->s[0] != ' ')
        snd_cue(SND_NOTE);
}

static void input_line(void)
{
    uint8_t from = 0, n = typed_n;
    scr_open(INPUT_ROW, PAL_INPUT);
    scr_put(INPUT_ROW, 0, INK_TEXT, ">", 1);
    if (leaving)
        text(INPUT_ROW, 1, INK_HINT, TXT_ESC " again to leave the room");
    else if (!n)
        text(INPUT_ROW, 1, INK_HINT, hints[st[O_PHASE]]);
    else {
        if (n > SCR_COLS - 2) {
            from = n - (SCR_COLS - 2);
            n = SCR_COLS - 2;
        }
        scr_put(INPUT_ROW, 1, INK_TEXT, typed + from, n);
        scr_put(INPUT_ROW, n + 1, INK_TEXT, "_", 1);
    }
    scr_close();
}

void play_reset(void)
{
    on = 0;
    chat_n = chat_at = chat_back = 0;
    typed_n = sending = leaving = 0;
}

void play_enter(void)
{
    scr_begin();
#if SIDE
    scr_panel(CHAT_COLS);
#endif
    memset(seats_shown, 0xFF, sizeof(seats_shown));
    shown_turn = st[O_TURN];
    shown_clock = 0;
    head();
    scores();
    chat_all();                         /* (what came with the first STATE) */
    input_line();
    scr_show();
    on = 1;
}

void play_state(void)
{
    static const uint8_t cues[] = { SND_NOTE, SND_DEAL, SND_VOTE, SND_RESULT, SND_OVER };
    uint8_t c = st[O_CLOCK];
    head();
    scores();
    if (shown_turn != st[O_TURN]) {
        snd_cue(cues[st[O_PHASE]]);
        shown_turn = st[O_TURN];        /* (after the call: compared and stored in one go, zsdcc stores
                                         * the difference) */
        if (!typed_n)
            input_line();
    } else if (c != shown_clock && c && c <= 10 && (st[O_PHASE] == PH_WRITE || st[O_PHASE] == PH_VOTE))
        snd_cue(SND_CLOCK);
    shown_clock = c;
}

static void look(uint8_t up)
{
    uint8_t most = chat_n > CHAT_ROWS ? chat_n - CHAT_ROWS : 0, was = chat_back;
    if (up)
        chat_back = most - chat_back < PAGE ? most : chat_back + PAGE;
    else
        chat_back = chat_back < PAGE ? 0 : chat_back - PAGE;
    if (chat_back != was) {
#ifdef __H89__                          /* (a line at 9600 baud: most of the page is there already) */
        scr_shift(CHAT_TOP, up ? chat_back - was : was - chat_back, !up);
#endif
        chat_all();
    }
}

uint8_t play_frame(void)
{
    uint8_t k, changed = 0;
    if (leaving && --leaving == 0)
        changed = 1;
    while (!sending && (k = input_key()) != KEY_NONE) {
        if (k == KEY_ESC) {
            if (typed_n)
                typed_n = 0;
            else if (leaving)
                return 1;
            else
                leaving = LEAVE_FOR;
            changed = 1;
            continue;
        }
        if (leaving) {
            leaving = 0;
            changed = 1;
        }
        if (k == KEY_UP || k == KEY_DOWN) {
            look(k == KEY_UP);
            continue;
        }
        if (!typed_n)
            typed_turn = st[O_TURN];
        if (k == KEY_RETURN)
            sending = 1;
        else if (k == KEY_BACK) {
            if (typed_n)
                --typed_n;
        } else if (k >= ' ' && k < 127 && typed_n < SAY_LEN)
            typed[typed_n++] = k;
        changed = 1;
    }
    if (sending && net_say(typed_turn, typed, typed_n)) {
        sending = typed_n = 0;
        changed = 1;
        if (chat_back) {
            chat_back = 0;
            chat_all();
        }
    }
    if (changed) {
        input_line();
        if (st[O_NLET] && lit() != shown_lit)
            letters();
    }
    return 0;
}
