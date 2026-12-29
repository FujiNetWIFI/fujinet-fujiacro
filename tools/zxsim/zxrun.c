/* zxrun -- FujiAcro's ZX Spectrum tape on the FujiNet Go Spectrum desktop's
 * core (FUSE, the card's own firmware, the in-process FujiNet: the user's play
 * path, paced in real time). (FujiNet Golf's tools/zxgo/zxrun.c.)
 *
 *   zxrun OUTDIR MAP TAP LIBFUJINET SCRIPT      (tools/zxsim/rig.sh runs it)
 *
 * The machine ($MODEL: 48k plus 128k plus2 plus2a plus3; default 48k) starts
 * in the FujiNet's CONFIG, the tape is put in slot 1 by its keys and booted;
 * then the script, a command a line (# a comment). Frames are the machine's,
 * fifty a second; every key is pressed on its matrix. A symbol is a name from
 * MAP (its C names with no underscore will do), with +n.
 *
 *   wait N                    N frames
 *   until SYM V N             till the byte at SYM is V; exit 2 after N frames
 *   say TEXT                  TEXT typed, a key every KEYGAP frames (5), down for
 *                             three; the next line's wait counts after it
 *   roll TEXT                 the same, each key let go only after the next is
 *                             down, as fast hands do (small letters and spaces)
 *   ret / esc / bs / up / down   those keys
 *   hold KEY[+KEY] N          Spectrum keys (A, SPACE, CAPS, SYM, JOYUP...) for N frames
 *   press KEY / let KEY       a key down, and up again
 *   answer                    a phrase for the letters in st, and ENTER
 *   text NAME                 what the program means to show (scr_shown) and the
 *                             screen itself to OUTDIR/NAME.mem, the picture to NAME.ppm
 *   shot NAME                 the picture alone
 *   passes N FILE SYM[,SYM]   N frames, the bytes at SYM (to 8) after each to OUTDIR/FILE
 *   poke SYM V / peek SYM [N]
 *   wav FILE                  the sound from here to the end
 *   guard                     how many of the machine's frames the interrupt had
 */
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "zxdebug.h"
#include "zxsession.h"

/* the host's lock (core/zx/host.c): the machine runs a frame holding it */
void zx_host_lock(void);
void zx_host_unlock(void);

static zxsession *sess;
static zxdebug *dbg;
static const char *outdir;
static FILE *log_file;
static double began;

/* ---- the map ---- */

typedef struct { char name[48]; int addr; } symbol;
static symbol syms[8192];
static int sym_count;

static void load_map(const char *file)
{
    FILE *in = fopen(file, "r");
    char line[512];
    if (!in) {
        fprintf(stderr, "zxrun: %s: %s\n", file, strerror(errno));
        exit(2);
    }
    while (fgets(line, sizeof line, in) && sym_count < 8192) {
        char name[64];
        unsigned addr;
        if (sscanf(line, "%63s = $%x ;", name, &addr) == 2 && strlen(name) < 48) {
            strcpy(syms[sym_count].name, name);
            syms[sym_count++].addr = (int)addr;
        }
    }
    fclose(in);
}

/* a symbol's address, or that of a byte N after it: SYM+N */
static int find(const char *full)
{
    char name[64];
    snprintf(name, sizeof name, "%s", full);
    char *plus = strchr(name, '+');
    if (plus) {
        *plus = 0;
        int addr = find(name);
        return addr < 0 ? addr : addr + atoi(plus + 1);
    }
    for (int num = 0; num < sym_count; num++)
        if (!strcmp(syms[num].name, name) || (syms[num].name[0] == '_' && !strcmp(syms[num].name + 1, name)))
            return syms[num].addr;
    return -1;
}

static int must(const char *name)
{
    int addr = find(name);
    if (addr < 0) {
        fprintf(stderr, "zxrun: no %s in the map\n", name);
        exit(2);
    }
    return addr;
}

/* ---- little things ---- */

static double now_s(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}

static void sleep_ms(int msec)
{
    struct timespec span = {msec / 1000, (long)(msec % 1000) * 1000000L};
    nanosleep(&span, NULL);
}

static void note(const char *fmt, ...)
{
    va_list args;
    fprintf(log_file, "%8.2f ", now_s() - began);
    va_start(args, fmt);
    vfprintf(log_file, fmt, args);
    va_end(args);
    fputc('\n', log_file);
    fflush(log_file);
}

static void peeks(int addr, void *into, int len)
{
    zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)addr, into, len);
}

static uint8_t peek(int addr)
{
    uint8_t val = 0;
    peeks(addr, &val, 1);
    return val;
}

static void poke(int space, int addr, const uint8_t *data, int len)
{
    zx_host_lock();
    for (int spot = 0; spot < len; spot++)
        zxdebug_write(dbg, space, (uint32_t)(addr + spot), data[spot]);
    zx_host_unlock();
}

static void poke1(int addr, uint8_t val)
{
    poke(ZX_SPACE_CPU, addr, &val, 1);
}

static long slurp(const char *file, uint8_t *buf, long max)
{
    FILE *in = fopen(file, "rb");
    long len;
    if (!in)
        return -1;
    len = (long)fread(buf, 1, (size_t)max, in);
    fclose(in);
    return len;
}

/* ---- CONFIG's screen as text ---- */

static int config_has(const char *text)
{
    static char buf[8192];
    zxsession_screen_text(sess, buf, sizeof buf, 0);
    return strstr(buf, text) != NULL;
}

static int wait_text(const char *text, double secs)
{
    double end = now_s() + secs;
    while (now_s() < end) {
        if (config_has(text))
            return 1;
        sleep_ms(50);
    }
    return config_has(text);
}

/* ---- keys ---- */

static int key_target(const char *name)
{
    if (!strcmp(name, "CAPS"))
        return ZX_TARGET_CAPS_SHIFT;
    if (!strcmp(name, "SYM"))
        return ZX_TARGET_SYMBOL_SHIFT;
    /* the joystick in the card's Kempston socket */
    static const char *const stick[] = { "JOYUP", "JOYDOWN", "JOYLEFT", "JOYRIGHT", "JOYFIRE" };
    for (int act = 0; act < ZX_JOY_PER_PORT; act++)
        if (!strcmp(stick[act], name))
            return ZX_TARGET_JOY(0, act);
    for (int row = 0; row < ZX_KEY_ROWS; row++)
        for (int col = 0; col < ZX_KEY_COLS; col++) {
            const char *key = zx_key_name(row, col);
            if (key && !strcmp(key, name))
                return ZX_TARGET_KEY(row, col);
        }
    return -1;
}

static void press(const char *names, double secs)
{
    char buf[64];
    int held[3], count = 0;
    snprintf(buf, sizeof buf, "%s", names);
    for (char *key = buf; key && count < 3;) {
        char *plus = strchr(key, '+');
        if (plus)
            *plus = 0;
        held[count] = key_target(key);
        if (held[count] < 0) {
            note("no key %s", key);
            return;
        }
        count++;
        key = plus ? plus + 1 : NULL;
    }
    for (int num = 0; num < count; num++)
        zxsession_press(sess, held[num], 1);
    sleep_ms((int)(secs * 1000));
    for (int num = count - 1; num >= 0; num--)
        zxsession_press(sess, held[num], 0);
    sleep_ms(100);
}

/* ---- dumps ---- */

static void save(const char *name, const char *ext, const void *data, size_t len)
{
    char file[1024];
    FILE *out;
    snprintf(file, sizeof file, "%s/%s.%s", outdir, name, ext);
    if ((out = fopen(file, "wb"))) {
        fwrite(data, 1, len, out);
        fclose(out);
    }
}

/* scr_shown and the screen, from a moment the program waits for a frame */
static void text(const char *name)
{
    static uint8_t mem[1536 + 6912];
    int from = must("l_frame_wait_00101"), to = must("plat_rand"), idle = 0;
    for (int tries = 0; tries < 1000 && !idle; tries++) {
        zxdebug_cpu cpu;
        zx_host_lock();
        zxdebug_cpu_get(dbg, &cpu);
        idle = (cpu.pc >= from && cpu.pc < to) || (cpu.stack_n && cpu.stack[0] >= from && cpu.stack[0] < to);
        peeks(must("scr_shown"), mem, 1536);
        peeks(0x4000, mem + 1536, 6912);
        zx_host_unlock();
        if (!idle)
            sleep_ms(3);
    }
    if (!idle)
        note("text %s: the program was never idle", name);
    save(name, "mem", mem, sizeof mem);
}

static void shot(const char *name)
{
    static uint32_t dots[ZXSESSION_FB_MAX_WIDTH * ZXSESSION_FB_MAX_HEIGHT];
    uint64_t serial = 0;
    int wide, high;
    char file[1024];
    FILE *out;
    zxsession_copy_frame(sess, dots, &serial);
    zxsession_frame_size(sess, &wide, &high);
    snprintf(file, sizeof file, "%s/%s.ppm", outdir, name);
    if (!(out = fopen(file, "wb")))
        return;
    fprintf(out, "P6\n%d %d\n255\n", wide, high);
    for (int spot = 0; spot < wide * high; spot++) {
        unsigned char rgb[3] = {(unsigned char)(dots[spot] >> 16), (unsigned char)(dots[spot] >> 8), (unsigned char)dots[spot]};
        fwrite(rgb, 1, 3, out);
    }
    fclose(out);
}

/* ---- the frames the program's interrupt had, against the machine's ---- */

static int a_frames;
static volatile int counting, quit;
static long missed, had;

static void *counter(void *arg)
{
    (void)arg;
    uint8_t last = 0;
    uint64_t last_machine = 0;
    int primed = 0;
    while (!quit) {
        sleep_ms(4);
        if (!counting) {
            primed = 0;
            continue;
        }
        zx_host_lock();
        uint8_t now = peek(a_frames);
        uint64_t machine = zxsession_frame_count(sess);
        zx_host_unlock();
        if (primed) {
            long ran = (long)(machine - last_machine), ours = (uint8_t)(now - last);
            if (ran > ours + 1)         /* (one may fall between the two readings) */
                missed += ran - ours;
            had += ours;
        }
        primed = 1;
        last = now;
        last_machine = machine;
    }
    return NULL;
}

/* ---- the sound: the machine's, pulled as a sound card would pull it ---- */

#define RATE ZXSESSION_AUDIO_RATE
static int16_t *taken;
static volatile int taken_n, taken_max, recording;

static void *recorder(void *arg)
{
    static float buf[RATE / 5 * 2];
    double from = now_s();
    long asked = 0;
    (void)arg;
    while (!quit) {
        sleep_ms(5);
        long due = (long)((now_s() - from) * RATE) - asked;
        if (due <= 0)
            continue;
        if (due > RATE / 5)
            due = RATE / 5;
        asked += due;
        memset(buf, 0, sizeof buf);
        zxsession_render_audio(sess, buf, (int)due);
        for (long spot = 0; spot < due && recording && taken_n < taken_max; spot++) {
            float val = (buf[spot * 2] + buf[spot * 2 + 1]) * 16000;
            taken[taken_n++] = (int16_t)(val > 32767 ? 32767 : val < -32767 ? -32767 : val);
        }
    }
    return NULL;
}

static void record(void)
{
    if (!taken) {
        taken_max = RATE * 120;
        taken = malloc((size_t)taken_max * 2);
    }
    taken_n = 0;
    recording = 1;
}

static void silence(const char *name)
{
    recording = 0;
    sleep_ms(20);
    uint32_t size = (uint32_t)taken_n * 2;
    uint32_t head[11] = {0x46464952, size + 36, 0x45564157, 0x20746D66, 16, 0x00010001, RATE, RATE * 2, 0x00100002,
                         0x61746164, size};
    char file[1024];
    FILE *out;
    snprintf(file, sizeof file, "%s/%s.wav", outdir, name);
    if ((out = fopen(file, "wb"))) {
        fwrite(head, 1, sizeof head, out);
        fwrite(taken, 1, size, out);
        fclose(out);
    }
}

/* ---- booting ---- */

/* the tape's program, the fourth block: the first 32 bytes of it, to know that
 * it is there (that its interrupt counts says that all of it is) */
static uint8_t image[32];
static int image_at;

static int read_tap(const char *file)
{
    static uint8_t tape[65536];
    long len = slurp(file, tape, sizeof tape), spot = 0;
    int start = 0;
    for (int num = 0; spot + 2 <= len; num++) {
        long size = tape[spot] | tape[spot + 1] << 8;
        const uint8_t *body = tape + spot + 2;
        if (num == 2)
            start = body[14] | body[15] << 8;
        if (num == 3) {
            if (size < 34)
                return 0;
            memcpy(image, body + 1, 32);
            image_at = start;
            return start != 0;
        }
        spot += 2 + size;
    }
    return 0;
}

/* the lobby's appkeys (creator 1, app 1): the name (key 0), the room (ours,
 * 15h); written once the tape is in slot 1 (a FujiNet/ folder would come
 * first in the list, and CONFIG takes the slot's file by its place). An empty
 * variable: no such key. */
static void appkey(const char *sdcard, const char *key, const char *env, const char *otherwise)
{
    const char *val = getenv(env);
    char file[1024];
    FILE *out;
    if (!val)
        val = otherwise;
    snprintf(file, sizeof file, "%s/FujiNet/%s.key", sdcard, key);
    if (!*val) {
        unlink(file);
        return;
    }
    if ((out = fopen(file, "w"))) {
        fputs(val, out);
        fclose(out);
    }
}

static void appkeys(void)
{
    const char *sdcard = zxsession_sd_path(sess);
    char dir[1024];
    snprintf(dir, sizeof dir, "%s/FujiNet", sdcard);
    mkdir(dir, 0755);
    appkey(sdcard, "00010100", "NAME", "ZX");
    appkey(sdcard, "00010115", "ROOM", "tcp://127.0.0.1:9917/?table=dev1");
}

static int boot(void)
{
    if (!wait_text("Host Slots", 40))
        return 0;
    sleep_ms(1000);
    press("ENTER", 0.15);
    if (!wait_text("acro.tap", 30))
        return 0;
    sleep_ms(3000);
    /* the bar (a yellow paper) on row 3, the tape's, under the list's header:
     * a key while CONFIG still reads the folder is lost */
    for (int tries = 0;; tries++) {
        uint8_t row2 = peek(0x5800 + 2 * 32 + 1), row3 = peek(0x5800 + 3 * 32 + 1);
        if (((row3 >> 3) & 7) == 6 && ((row2 >> 3) & 7) != 6)
            break;
        if (tries == 8)
            return 0;
        press("CAPS+6", 0.15);
        sleep_ms(1000);
    }
    press("ENTER", 0.15);
    if (!wait_text("Put it in which slot?", 20))
        return 0;
    sleep_ms(1000);
    press("ENTER", 0.15);
    if (!wait_text("Back to the hosts", 20))
        return 0;
    appkeys();
    sleep_ms(1000);
    press("CAPS+SPACE", 0.3);
    if (!wait_text("Boot slot 1", 20))
        return 0;
    sleep_ms(1000);
    press("CAPS+SPACE", 0.3);
    for (int tries = 0, moves = 0; tries < 900; tries++) {
        uint8_t have[32], was = peek(a_frames);
        sleep_ms(100);
        peeks(image_at, have, sizeof have);
        moves = !memcmp(have, image, sizeof have) && peek(a_frames) != was ? moves + 1 : 0;
        if (moves == 4)
            return 1;
    }
    return 0;
}

static int machine_by_name(const char *name)
{
    static const char *const names[ZX_MACHINE_COUNT] = {"16k", "48k", "plus", "128k", "plus2", "plus2a", "plus3"};
    for (int num = 0; num < ZX_MACHINE_COUNT; num++)
        if (!strcmp(name, names[num]))
            return num;
    return -1;
}

/* ---- the script ---- */

static char wav_name[256];

static void frames(long count)
{
    uint64_t end = zxsession_frame_count(sess) + (uint64_t)count;
    while (zxsession_frame_count(sess) < end)
        sleep_ms(2);
}

/* the keys that type C: how many, their targets */
static int keys_for(uint8_t c, int *held)
{
    static const char *const marks[] = { "!1", "@2", "#3", "$4", "%5", "&6", "'7", "(8", ")9", "_0", ":Z", "?C", "/V",
        "~A", "|S", "\\D", "{F", "}G", "<R", ">T", "\"P", ";O", "]U", "[Y", "=L", "+K", "-J", "^H", ".M", ",N", "*B" };
    char name[2] = { 0, 0 };
    if (c == ' ')
        return held[0] = key_target("SPACE"), 1;
    if (c >= 'a' && c <= 'z')
        return name[0] = c - 32, held[0] = key_target(name), 1;
    if (c >= '0' && c <= '9')
        return name[0] = c, held[0] = key_target(name), 1;
    if (c >= 'A' && c <= 'Z')
        return name[0] = c, held[0] = ZX_TARGET_CAPS_SHIFT, held[1] = key_target(name), 2;
    for (unsigned num = 0; num < sizeof marks / sizeof *marks; num++)
        if ((uint8_t)marks[num][0] == c)
            return name[0] = marks[num][1], held[0] = ZX_TARGET_SYMBOL_SHIFT, held[1] = key_target(name), 2;
    note("no key types %02X", c);
    return 0;
}

static void type(uint8_t c)
{
    const char *gap = getenv("KEYGAP");
    int held[2], count = keys_for(c, held), every = gap ? atoi(gap) : 5;
    for (int num = 0; num < count; num++)
        zxsession_press(sess, held[num], 1);
    frames(3);
    while (count-- > 0)
        zxsession_press(sess, held[count], 0);
    frames(every > 3 ? every - 3 : 1);
}

static void hold(const char *names, int count)
{
    char buf[64];
    int held[3], num = 0;
    snprintf(buf, sizeof buf, "%s", names);
    for (char *key = strtok(buf, "+"); key && num < 3; key = strtok(NULL, "+"))
        if ((held[num] = key_target(key)) >= 0)
            num++;
        else
            note("no key %s", key);
    for (int now = 0; now < num; now++)
        zxsession_press(sess, held[now], 1);
    frames(count);
    while (num-- > 0)
        zxsession_press(sess, held[num], 0);
    frames(3);
}

static const char *const words[26] = {
    "Angry", "Bears", "Can", "Dance", "Every", "Friday", "Giggling", "Happily", "In", "Jazz", "Kilts", "Long",
    "Moonlit", "Nights", "Over", "Purple", "Quiet", "Rivers", "Singing", "To", "Unusual", "Violins", "With",
    "Xylophone", "Yodeling", "Zebras"
};

static int run(const char *script)
{
    FILE *in = fopen(script, "r");
    char line[512], cmd[32], one[256], two[256], three[256];
    if (!in) {
        note("FAIL: %s: %s", script, strerror(errno));
        return 1;
    }
    while (fgets(line, sizeof line, in)) {
        line[strcspn(line, "\n")] = 0;
        one[0] = two[0] = three[0] = 0;
        if (line[0] == '#' || sscanf(line, "%31s %255s %255s %255s", cmd, one, two, three) < 1)
            continue;
        note("> %s", line);
        if (!strcmp(cmd, "wait")) {
            frames(atol(one));
        } else if (!strcmp(cmd, "until")) {
            int addr = must(one), val = (int)strtol(two, NULL, 0);
            uint64_t end = zxsession_frame_count(sess) + strtoull(three, NULL, 0);
            while (peek(addr) != val) {
                if (zxsession_frame_count(sess) > end) {
                    note("FAIL: until %s %d ran out (it is %d)", one, val, peek(addr));
                    text("failed");
                    shot("failed");
                    return 2;
                }
                sleep_ms(2);
            }
        } else if (!strcmp(cmd, "say")) {
            for (const char *key = line + 4; *key; key++)
                type((uint8_t)*key);
        } else if (!strcmp(cmd, "roll")) {
            int last = -1, held[2];
            for (const char *key = line + 5; *key; key++) {
                keys_for((uint8_t)*key, held);
                if (held[0] == last) {      /* (the same key twice: up between) */
                    zxsession_press(sess, last, 0);
                    frames(3);
                    last = -1;
                }
                zxsession_press(sess, held[0], 1);
                frames(2);
                if (last >= 0)
                    zxsession_press(sess, last, 0);
                frames(3);
                last = held[0];
            }
            zxsession_press(sess, last, 0);
            frames(3);
        } else if (!strcmp(cmd, "ret")) {
            hold("ENTER", 4);
        } else if (!strcmp(cmd, "esc")) {
            hold("CAPS+SPACE", 4);
        } else if (!strcmp(cmd, "bs")) {
            hold("CAPS+0", 4);
        } else if (!strcmp(cmd, "up")) {
            hold("CAPS+7", 4);
        } else if (!strcmp(cmd, "down")) {
            hold("CAPS+6", 4);
        } else if (!strcmp(cmd, "press") || !strcmp(cmd, "let")) {
            zxsession_press(sess, key_target(one), cmd[0] == 'p');
            frames(4);
        } else if (!strcmp(cmd, "hold")) {
            hold(one, atoi(two));
        } else if (!strcmp(cmd, "answer")) {
            int at = must("st"), count = peek(at + 7);
            for (int num = 0; num < count; num++) {
                for (const char *key = words[(peek(at + 8 + num) - 'A') % 26]; *key; key++)
                    type((uint8_t)*key);
                if (num + 1 < count)
                    type(' ');
            }
            hold("ENTER", 4);
        } else if (!strcmp(cmd, "text")) {
            text(one);
            shot(one);
        } else if (!strcmp(cmd, "shot")) {
            shot(one);
        } else if (!strcmp(cmd, "passes")) {
            char file[1024];
            int at[8], count = 0;
            FILE *out;
            snprintf(file, sizeof file, "%s/%s", outdir, two);
            for (char *name = strtok(three, ","); name && count < 8; name = strtok(NULL, ","))
                at[count++] = must(name);
            if (!(out = fopen(file, "a")))
                return 1;
            for (long left = atol(one); left > 0; left--) {
                frames(1);
                zx_host_lock();
                for (int num = 0; num < count; num++)
                    fprintf(out, "%u%c", peek(at[num]), num + 1 < count ? ' ' : '\n');
                zx_host_unlock();
            }
            fclose(out);
        } else if (!strcmp(cmd, "poke")) {
            poke1(must(one), (uint8_t)strtol(two, NULL, 0));
        } else if (!strcmp(cmd, "peek")) {
            char hex[256] = "";
            int count = two[0] ? atoi(two) : 1, used = 0;
            for (int spot = 0; spot < count && spot < 64; spot++)
                used += snprintf(hex + used, sizeof hex - (size_t)used, " %02X", peek(must(one) + spot));
            note("%s:%s", one, hex);
        } else if (!strcmp(cmd, "wav")) {
            snprintf(wav_name, sizeof wav_name, "%s", one);
            wav_name[strcspn(wav_name, ".")] = 0;
            record();
        } else if (!strcmp(cmd, "guard")) {
            note("guard: the interrupt had %ld frames and missed %ld", had, missed);
        } else {
            note("FAIL: what is \"%s\"?", line);
            return 1;
        }
    }
    fclose(in);
    return 0;
}

static void finish(void)
{
    /* the stack's room, painted A5h at the start */
    enum { LOW = 0xFB20, TOP = 0xFDFD };
    uint8_t room[TOP - LOW];
    int free_now = 0;
    peeks(LOW, room, sizeof room);
    while (free_now < (int)sizeof room && room[free_now] == 0xA5)
        free_now++;
    note("STACK %d of %d bytes never touched", free_now, TOP - LOW);
}

int main(int argc, char **argv)
{
    char config[1024], data[1024], file[1024], dest[1024];
    if (argc != 6) {
        fprintf(stderr, "usage: zxrun OUTDIR MAP TAP LIBFUJINET SCRIPT\n");
        return 2;
    }
    outdir = argv[1];
    load_map(argv[2]);
    if (!read_tap(argv[3])) {
        fprintf(stderr, "zxrun: %s: no program block\n", argv[3]);
        return 2;
    }
    mkdir(outdir, 0755);
    snprintf(config, sizeof config, "%s/config", outdir);
    snprintf(data, sizeof data, "%s/data", outdir);
    {   /* a fresh session each run: CONFIG lists the SD's files by place */
        char cmd[2200];
        snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s'", config, data);
        if (system(cmd) != 0)
            return 2;
    }
    mkdir(config, 0755);
    mkdir(data, 0755);
    snprintf(file, sizeof file, "%s/zxrun.log", outdir);
    if (!(log_file = fopen(file, "w")))
        return 2;
    a_frames = must("vbi_count");

    zxsession_paths paths = {config, data, argv[4], NULL};
    sess = zxsession_new(&paths);
    if (!sess)
        return 1;
    zxsession_start_opts opts;
    zxsession_default_opts(sess, &opts);
    opts.enable_audio = 0;
    opts.enable_gamepad = 0;
    began = now_s();
    if (zxsession_start(sess, &opts) != 0) {
        note("FAIL: %s", zxsession_last_error(sess));
        return 1;
    }
    dbg = zxsession_debugger(sess);
    if (zxsession_import_to_sd(sess, argv[3], dest, sizeof dest) != 0) {
        note("FAIL: %s: %s", argv[3], zxsession_last_error(sess));
        return 1;
    }
    pthread_t thread, ears;
    pthread_create(&thread, NULL, counter, NULL);
    pthread_create(&ears, NULL, recorder, NULL);
    const char *model = getenv("MODEL");
    int machine = machine_by_name(model ? model : "48k"), failed = 1;
    if (machine < 0) {
        fprintf(stderr, "zxrun: no machine %s\n", model);
        _exit(2);
    }
    zxsession_set_int(sess, "enable_gamepad", 0);   /* (a restart reads the store again) */
    zxsession_set_int(sess, "enable_audio", 0);
    zxsession_set_int(sess, "machine", machine);
    zxsession_restart(sess);
    if (!boot()) {
        note("FAIL: no boot");
        shot("failed");
    } else {
        note("booted: a %s, the card's kind %d, an AY %d", model ? model : "48k", peek(must("zx_kind")), peek(must("zx_ay")));
        counting = 1;
        failed = run(argv[5]);
    }
    if (wav_name[0])
        silence(wav_name);
    counting = 0;
    sleep_ms(50);
    finish();
    quit = 1;
    pthread_join(thread, NULL);
    pthread_join(ears, NULL);
    note(failed ? "FAIL" : "PASS");
    fclose(log_file);
    _exit(failed);                      /* (the session's threads: no teardown wait) */
}
