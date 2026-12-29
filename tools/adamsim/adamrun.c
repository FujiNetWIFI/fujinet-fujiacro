/*
 * adamrun.c -- FujiAcro on the Coleco Adam, in adamcore's library (the
 * FujiNet Go Adam desktop's core). (FujiNet Golf's tools/tmssim/tmsrun.c.)
 *
 *   adamrun MAP SCENARIO OUTDIR      (tools/adamsim/rig.sh runs it)
 *
 * FujiNet-PC (an ADAM build) dials our AdamNet-over-IP listener
 * ($ADAMRUN_BOIP, default 9990),
 * waited for before the machine is run; EOS then boots whatever FujiNet-PC
 * has mounted, and the frames keep wall time, as the FujiNet and the server
 * do. The ROMs come from $ROMS (default ~/Workspace/adam-roms: OS7.rom,
 * EOS.rom, WP.rom). A symbol is a name from MAP (z88dk's; its C names with no
 * underscore will do), with +n or a hex address
 * (0x...). The scenario's lines:
 *
 *   wait N                    N frames
 *   until SYM V [N]           frames till the byte at SYM is V (N at most: 3600)
 *   untilne SYM V [N]         ... till it isn't V
 *   poke SYM V...             bytes into RAM (decimal or 0x..)
 *   pokew SYM V               a 16-bit word, little-endian
 *   peek SYM [N]              N bytes (1), printed in hex
 *   peekw SYM                 a word, printed in decimal
 *   dump FILE [ADDR LEN]      RAM (all 64K) to OUTDIR/FILE
 *   vram FILE                 the 16K of VRAM, then the 8 registers
 *   shot FILE                 the picture (PPM) to OUTDIR/FILE
 *   joy HI LO                 controller 1's word (idle 0x7F 0x7F)
 *   key CODE                  a character from the Adam's keyboard
 *   reset                     the machine's RESET (a cartridge never sees it)
 *   wav FILE                  the sound from here to the end, OUTDIR/FILE
 *   prof LO HI N              N frames, the cycles spent with the PC in LO..HI-1
 *   hist FILE N               N frames, the cycles at each PC, most first
 *   regs                      the CPU's registers, printed
 *   say TEXT                  TEXT typed, a key every KEYGAP frames (6)
 *   ret / esc / bs / up / down   those keys
 *   answer                    a phrase for the letters in st, and RETURN
 *   text NAME                 the letters and colors on the screen (scr_shown) to
 *                             OUTDIR/NAME.mem, the picture to NAME.ppm
 *   passes N FILE SYM[,SYM]   N frames, the bytes at SYM (to 8) after each to OUTDIR/FILE
 *   guard                     print the VDP timing guard's count and first faults
 *   guard reset               ...or start its count again (after another program: CONFIG)
 *   echo TEXT                 printed
 *
 * The VDP timing guard (always on): while the display is on (R1 bit 6) and
 * the beam is in the 192 active lines, the TMS9918 needs ~8 us (29 T) between
 * CPU accesses to its data port and before the next access of either port;
 * after a read address is set, the first data read has the same wait. adamcore
 * does not model the window, so a too-fast access passes in emulation and
 * corrupts on hardware. Times are taken at instruction start (the same offset
 * for every OUT), so spacings are exact. The run exits 3 at the end if any
 * violation was counted. ADAMRUN_NOGUARD=1 turns the exit code off (it still
 * counts).
 *
 * Exits 0 when the scenario ends; 2 if an `until` runs out.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "adamcore.h"
#include "adamcore_debug.h"

#define WIN 29                  /* T-states: 8 us at 3.579545 MHz = 28.6 */

static adamcore *mc;
static const char *outdir = ".";
static FILE *wavf;
static uint32_t wav_n;
static uint64_t frames;

/* ---- the map ---- */
typedef struct { char *name; uint16_t a; } sym_t;
static sym_t *syms;
static int nsyms;

static void read_map(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[512], name[256];
    unsigned a;
    if (!f) { perror(path); exit(1); }
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%255s = $%x", name, &a) == 2) {
            syms = realloc(syms, (nsyms + 1) * sizeof *syms);
            syms[nsyms].name = strdup(name);
            syms[nsyms].a = (uint16_t)a;
            ++nsyms;
        }
    fclose(f);
}

static uint16_t addr_of(const char *s)
{
    char base[256];
    const char *plus = strchr(s, '+');
    long off = plus ? strtol(plus + 1, NULL, 0) : 0;
    int i, n = plus ? (int)(plus - s) : (int)strlen(s);
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        return (uint16_t)(strtol(s, NULL, 16) + off);
    snprintf(base, sizeof base, "%.*s", n, s);
    for (i = 0; i < nsyms; ++i)
        if (!strcmp(syms[i].name, base) || (syms[i].name[0] == '_' && !strcmp(syms[i].name + 1, base)))
            return (uint16_t)(syms[i].a + off);
    fprintf(stderr, "adamrun: no symbol %s\n", base);
    exit(1);
}

/* ---- the exec hook: the cycle count at each instruction's start, profiling,
 *      and the guard's clock ---- */
static uint64_t now_cyc;
static uint16_t pr_lo, pr_hi, pr_last;
static uint64_t pr_cyc, pr_prev, pr_in;
static uint64_t *pr_hist;
static int prof_on;

static int exec_hook(void *ud, adamcore *c, uint16_t pc)
{
    adamcore_z80_regs r;
    (void)ud;
    adamcore_get_regs(c, &r);
    now_cyc = r.cycles;
    if (prof_on) {
        if (pr_prev) {
            uint64_t d = r.cycles - pr_prev;
            if (pr_hist)
                pr_hist[pr_last] += d;
            else if (pr_last >= pr_lo && pr_last < pr_hi) {
                pr_cyc += d;
                if (!(pc >= pr_lo && pc < pr_hi))
                    ++pr_in;
            }
        }
        pr_prev = r.cycles;
        pr_last = pc;
    }
    return 0;
}

/* ---- the VDP timing guard ---- */
static uint64_t g_last;         /* cycle of the last VDP access (0: none) */
static int g_last_data;         /* ...and was it the data port */
static int g_read_pending;      /* an address for READ was set: first data read waits */
static int g_ctl_half;          /* the control port's first byte was written */
static uint64_t g_faults;
static uint64_t g_checked;
#define G_SHOW 12
static struct { uint64_t frame; int line; uint16_t pc; unsigned gap; int what; } g_first[G_SHOW];

static int display_active(void)
{
    uint8_t regs[8], st;
    uint16_t va;
    int line;
    adamcore_vdp_state(mc, regs, &st, &va);
    adamcore_debug_beam(mc, &line, NULL);
    return (regs[1] & 0x40) && line < 192;
}

static void bus_hook(void *ud, int kind, uint16_t port, uint8_t val)
{
    int data, write;
    unsigned gap;
    (void)ud;
    if (kind != ADAMCORE_BUS_IO_R && kind != ADAMCORE_BUS_IO_W)
        return;
    if ((port & 0xE0) != 0xA0)  /* the VDP at A0-BF: even = data, odd = control */
        return;
    data = !(port & 1);
    write = kind == ADAMCORE_BUS_IO_W;
    if (!data) {                /* control: the second byte of a pair finishes an address */
        if (write) {
            if (g_ctl_half) {
                g_ctl_half = 0;
                g_read_pending = !(val & 0x40) && !(val & 0x80);
            } else
                g_ctl_half = 1;
        } else
            g_ctl_half = 0;     /* a status read */
    }
    if (g_last && display_active()) {
        gap = (unsigned)(now_cyc - g_last);
        ++g_checked;
        /* data -> anything, and a read address -> its first data read, need the window */
        if ((g_last_data && gap < WIN) || (g_read_pending && data && !write && gap < WIN)) {
            if (g_faults < G_SHOW) {
                int line;
                adamcore_z80_regs r;
                adamcore_get_regs(mc, &r);
                adamcore_debug_beam(mc, &line, NULL);
                g_first[g_faults].frame = frames;
                g_first[g_faults].line = line;
                g_first[g_faults].pc = r.pc;
                g_first[g_faults].gap = gap;
                g_first[g_faults].what = (data ? 2 : 0) | write;
            }
            ++g_faults;
        }
    }
    if (data)
        g_read_pending = 0;
    g_last = now_cyc;
    g_last_data = data;
}

static void guard_report(void)
{
    uint64_t i, n = g_faults < G_SHOW ? g_faults : G_SHOW;
    printf("guard: %llu violations (%llu accesses checked while the display was on)\n",
           (unsigned long long)g_faults, (unsigned long long)g_checked);
    for (i = 0; i < n; ++i)
        printf("  frame %llu line %d pc %04X gap %u T (%s %s)\n",
               (unsigned long long)g_first[i].frame, g_first[i].line, g_first[i].pc,
               g_first[i].gap, g_first[i].what & 2 ? "data" : "ctl",
               g_first[i].what & 1 ? "write" : "read");
}

/* ---- running ---- */
static void after(void)
{
    ++frames;
    if (wavf) {
        int16_t buf[736];
        adamcore_render_audio(mc, buf, 736);
        fwrite(buf, 2, 736, wavf);
        wav_n += 736;
    }
}

/* live: a frame is 59,736 T-states at 3.579545 MHz; the run keeps that pace */
static int live;
static struct timespec live_t0;
static uint64_t live_n;

static void pace(void)
{
    struct timespec now, d;
    double due, t;
    if (!live)
        return;
    if (!live_n++)
        clock_gettime(CLOCK_MONOTONIC, &live_t0);
    due = (double)live_n * 59736.0 / 3579545.0;
    clock_gettime(CLOCK_MONOTONIC, &now);
    t = (double)(now.tv_sec - live_t0.tv_sec) + (double)(now.tv_nsec - live_t0.tv_nsec) / 1e9;
    if (due > t) {
        d.tv_sec = (time_t)(due - t);
        d.tv_nsec = (long)((due - t - (double)d.tv_sec) * 1e9);
        nanosleep(&d, NULL);
    }
}

static void frame(void)
{
    int ch;
    adamcore_debug_run(mc, 0, 0, &ch);
    after();
    pace();
}

static void wav_close(void)
{
    uint32_t bytes = wav_n * 2, v;
    if (!wavf)
        return;
    fseek(wavf, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wavf); v = 36 + bytes; fwrite(&v, 4, 1, wavf);
    fwrite("WAVEfmt ", 1, 8, wavf); v = 16; fwrite(&v, 4, 1, wavf);
    { uint16_t h[2] = { 1, 1 }; fwrite(h, 2, 2, wavf); }
    v = 44100; fwrite(&v, 4, 1, wavf); v = 88200; fwrite(&v, 4, 1, wavf);
    { uint16_t h[2] = { 2, 16 }; fwrite(h, 2, 2, wavf); }
    fwrite("data", 1, 4, wavf); fwrite(&bytes, 4, 1, wavf);
    fclose(wavf);
    wavf = NULL;
}

static FILE *out(const char *name, const char *mode)
{
    char path[1024];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s", outdir, name);
    f = fopen(path, mode);
    if (!f) { perror(path); exit(1); }
    return f;
}

static void shot(const char *name)
{
    int w, h, i;
    const uint16_t *fb = adamcore_framebuffer(mc, &w, &h);
    FILE *f = out(name, "wb");
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (i = 0; i < w * h; i++) {
        uint16_t p = fb[i];
        unsigned char rgb[3] = { (unsigned char)(((p >> 11) & 0x1F) << 3),
                                 (unsigned char)(((p >> 5) & 0x3F) << 2),
                                 (unsigned char)((p & 0x1F) << 3) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* a key, and the frames till the next */
static void type(uint8_t c)
{
    const char *g = getenv("KEYGAP");
    int n = g ? atoi(g) : 6;
    adamcore_inject_key(mc, c);
    while (n-- > 0)
        frame();
}

static const char *const words[26] = {
    "Angry", "Bears", "Can", "Dance", "Every", "Friday", "Giggling", "Happily", "In", "Jazz", "Kilts", "Long",
    "Moonlit", "Nights", "Over", "Purple", "Quiet", "Rivers", "Singing", "To", "Unusual", "Violins", "With",
    "Xylophone", "Yodeling", "Zebras"
};

int main(int argc, char **argv)
{
    adamcore_config cfg;
    char line[1024], dir[1024];
    const char *roms = getenv("ROMS");
    FILE *sc;
    int rc = 0, tries = 0;
    if (argc < 4) {
        fprintf(stderr, "usage: adamrun MAP SCENARIO OUTDIR\n");
        return 1;
    }
    outdir = argv[3];
    live = 1;
    if (!roms) {
        snprintf(dir, sizeof dir, "%s/Workspace/adam-roms", getenv("HOME"));
        roms = dir;
    }
    read_map(argv[1]);
    memset(&cfg, 0, sizeof cfg);
    {
        static char p1[1100], p2[1100], p3[1100];
        snprintf(p1, sizeof p1, "%s/OS7.rom", roms);
        snprintf(p2, sizeof p2, "%s/EOS.rom", roms);
        snprintf(p3, sizeof p3, "%s/WP.rom", roms);
        cfg.os7_rom_path = p1;
        cfg.eos_rom_path = p2;
        cfg.wp_rom_path = p3;
    }
    cfg.start_machine = ADAMCORE_MACHINE_ADAM;
    cfg.boip_listen_port = getenv("ADAMRUN_BOIP") ? atoi(getenv("ADAMRUN_BOIP")) : 9990;
    cfg.joystick_mode = 1;
    cfg.audio_rate = 44100;
    mc = adamcore_create(&cfg);
    if (!mc) { fprintf(stderr, "adamrun: adamcore_create failed (the ROMs?)\n"); return 1; }
    /* the FujiNet first (the core takes its call while it runs, and starts the
     * machine again then: EOS looks for its devices at power on) */
    while (!adamcore_boip_connected(mc) && ++tries < 1200)
        frame();
    if (!adamcore_boip_connected(mc)) {
        fprintf(stderr, "adamrun: no FujiNet-PC on the AdamNet link (port %d)\n", cfg.boip_listen_port);
        return 1;
    }
    adamcore_set_exec_hook(mc, exec_hook, NULL);
    adamcore_set_bus_hook(mc, bus_hook, NULL);
    sc = fopen(argv[2], "r");
    if (!sc) { perror(argv[2]); return 1; }
    while (fgets(line, sizeof line, sc)) {
        char cmd[64], a[512], b[512], c[64];
        int k = sscanf(line, "%63s %511s %511s %63s", cmd, a, b, c);
        if (k < 1 || cmd[0] == '#')
            continue;
        if (!strcmp(cmd, "wait")) {
            long n = strtol(a, NULL, 0);
            while (n-- > 0)
                frame();
        } else if (!strcmp(cmd, "until") || !strcmp(cmd, "untilne")) {
            uint16_t at = addr_of(a);
            uint8_t v = (uint8_t)strtol(b, NULL, 0);
            long n = k > 3 ? strtol(c, NULL, 0) : 3600;
            int ne = cmd[5] == 'n';
            while (n-- > 0 && ((adamcore_peek(mc, at) == v) == ne))
                frame();
            if ((adamcore_peek(mc, at) == v) == ne) {
                fprintf(stderr, "adamrun: %s %s %s ran out (frame %llu)\n", cmd, a, b,
                        (unsigned long long)frames);
                wav_close();
                return 2;
            }
        } else if (!strcmp(cmd, "poke")) {
            uint16_t at = addr_of(a);
            char *p = strchr(line, ' ');
            p = p ? strchr(p + 1, ' ') : NULL;
            while (p && *p) {
                char *e;
                long v = strtol(p, &e, 0);
                if (e == p)
                    break;
                adamcore_poke(mc, at++, (uint8_t)v);
                p = e;
            }
        } else if (!strcmp(cmd, "pokew")) {
            uint16_t at = addr_of(a);
            long v = strtol(b, NULL, 0);
            adamcore_poke(mc, at, (uint8_t)v);
            adamcore_poke(mc, (uint16_t)(at + 1), (uint8_t)(v >> 8));
        } else if (!strcmp(cmd, "peek")) {
            uint16_t at = addr_of(a);
            long n = k > 2 ? strtol(b, NULL, 0) : 1, j;
            printf("%s:", a);
            for (j = 0; j < n; ++j)
                printf(" %02X", adamcore_peek(mc, (uint16_t)(at + j)));
            printf("\n");
        } else if (!strcmp(cmd, "peekw")) {
            uint16_t at = addr_of(a);
            printf("%s: %u\n", a, adamcore_peek(mc, at) | adamcore_peek(mc, (uint16_t)(at + 1)) << 8);
        } else if (!strcmp(cmd, "dump")) {
            static uint8_t ram[65536];
            FILE *f = out(a, "wb");
            if (k > 3) {
                uint16_t at = addr_of(b);
                long n = strtol(c, NULL, 0);
                adamcore_peek_block(mc, at, ram, (uint32_t)n);
                fwrite(ram, 1, (size_t)n, f);
            } else {
                adamcore_peek_block(mc, 0, ram, 65536);
                fwrite(ram, 1, 65536, f);
            }
            fclose(f);
        } else if (!strcmp(cmd, "vram")) {
            uint8_t regs[8], st;
            uint16_t va;
            FILE *f = out(a, "wb");
            fwrite(adamcore_vdp_vram(mc), 1, 16384, f);
            adamcore_vdp_state(mc, regs, &st, &va);
            fwrite(regs, 1, 8, f);
            fclose(f);
        } else if (!strcmp(cmd, "shot")) {
            shot(a);
        } else if (!strcmp(cmd, "joy")) {
            adamcore_set_joystick(mc, 0, (uint16_t)(strtol(a, NULL, 0) << 8 | strtol(b, NULL, 0)));
        } else if (!strcmp(cmd, "key")) {
            adamcore_inject_key(mc, (uint8_t)strtol(a, NULL, 0));
        } else if (!strcmp(cmd, "reset")) {
            adamcore_request_reset(mc, 0);
        } else if (!strcmp(cmd, "wav")) {
            static const uint8_t hdr[44];
            wavf = out(a, "wb");
            fwrite(hdr, 1, 44, wavf);
        } else if (!strcmp(cmd, "prof") || !strcmp(cmd, "hist")) {
            long n, j;
            int ch;
            if (!strcmp(cmd, "prof")) {
                pr_lo = addr_of(a);
                pr_hi = addr_of(b);
                n = strtol(c, NULL, 0);
            } else {
                pr_hist = calloc(65536, sizeof *pr_hist);
                n = strtol(b, NULL, 0);
            }
            pr_cyc = pr_in = pr_prev = 0;
            prof_on = 1;
            for (j = 0; j < n; ++j) {
                adamcore_debug_run(mc, 0, 0, &ch);
                after();
            }
            prof_on = 0;
            if (pr_hist) {
                FILE *f = out(a, "w");
                long m;
                for (m = 0; m < 65536; ++m)
                    if (pr_hist[m])
                        fprintf(f, "%04lX %llu\n", m, (unsigned long long)pr_hist[m]);
                fclose(f);
                free(pr_hist);
                pr_hist = NULL;
            } else {
                printf("prof %s..%s: %llu cycles over %ld frames, %llu times in\n", a, b,
                       (unsigned long long)pr_cyc, n, (unsigned long long)pr_in);
            }
        } else if (!strcmp(cmd, "regs")) {
            adamcore_z80_regs r;
            adamcore_get_regs(mc, &r);
            printf("PC %04X SP %04X AF %02X%02X BC %02X%02X DE %02X%02X HL %02X%02X IX %04X IY %04X cycles %llu\n",
                   r.pc, r.sp, r.a, r.f, r.b, r.c, r.d, r.e, r.h, r.l, r.ix, r.iy, (unsigned long long)r.cycles);
        } else if (!strcmp(cmd, "guard")) {
            if (k > 1 && !strcmp(a, "reset"))   /* (what ran before us is not ours to answer for) */
                g_faults = g_checked = 0;
            else
                guard_report();
        } else if (!strcmp(cmd, "say")) {
            char *p = line + 4;
            for (; *p && *p != '\n'; ++p)
                type((uint8_t)*p);
        } else if (!strcmp(cmd, "ret")) {
            type(13);
        } else if (!strcmp(cmd, "esc")) {
            type(27);
        } else if (!strcmp(cmd, "bs")) {
            type(8);
        } else if (!strcmp(cmd, "up")) {
            type(0xA0);
        } else if (!strcmp(cmd, "down")) {
            type(0xA2);
        } else if (!strcmp(cmd, "answer")) {
            uint16_t at = addr_of("st");
            int j, m = adamcore_peek(mc, (uint16_t)(at + 7));
            for (j = 0; j < m; ++j) {
                const char *p = words[(adamcore_peek(mc, (uint16_t)(at + 8 + j)) - 'A') % 26];
                while (*p)
                    type((uint8_t)*p++);
                type(j + 1 < m ? ' ' : 13);
            }
        } else if (!strcmp(cmd, "text")) {
            static uint8_t cells[1536];
            char name[600];
            FILE *f;
            snprintf(name, sizeof name, "%s.mem", a);
            f = out(name, "wb");
            adamcore_peek_block(mc, addr_of("scr_shown"), cells, sizeof cells);
            fwrite(cells, 1, sizeof cells, f);
            fclose(f);
            snprintf(name, sizeof name, "%s.ppm", a);
            shot(name);
        } else if (!strcmp(cmd, "passes")) {
            long n = strtol(a, NULL, 0);
            uint16_t at[8];
            int j, m = 0;
            char *w;
            FILE *f = out(b, "a");
            for (w = strtok(c, ","); w && m < 8; w = strtok(NULL, ","))
                at[m++] = addr_of(w);
            while (n-- > 0) {
                frame();
                for (j = 0; j < m; ++j)
                    fprintf(f, "%u%c", adamcore_peek(mc, at[j]), j + 1 < m ? ' ' : '\n');
            }
            fclose(f);
        } else if (!strcmp(cmd, "echo")) {
            printf("%s", line + 5);
        } else {
            fprintf(stderr, "adamrun: what is \"%s\"?\n", cmd);
            return 1;
        }
    }
    wav_close();
    if (g_faults && !getenv("ADAMRUN_NOGUARD"))
        rc = 3;
    return rc;
}
