/*
 * plat.c -- an IBM PC, XT, PCjr or Tandy 1000 (or compatible): start-up,
 * the 60 Hz clock and quitting (FujiNet Golf's).
 *
 * The clock is the PIT's channel 0 sped up from 18.2 to 60 Hz (timer.asm).
 * The game's loop is one pass a jiffy; when it is behind, frame_wait
 * returns at once and the next pass comes sooner, a few at most, and a long
 * stall (an appkey, a slow network call) is let go, not raced after.
 *
 * ESC at the title goes back to the FujiNet lobby (lobby.c), the way the
 * FujiNet's other DOS games do.
 */
#include <string.h>
#include <stdlib.h>
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#include "nstrans.h"
#include "msdos.h"

#define CATCH_UP 30             /* jiffies behind: past this (a stall), let them go */
#define MAX_SKIP 4              /* passes in a row that don't wait, at most */
#define PIT_TICK 19886u         /* 1193182 / 60 (timer.asm's) */

uint16_t frame_count, bios_acc;
uint8_t plat_pcjr;
uint16_t plat_late;             /* passes that didn't wait (tools/dossim) */
uint8_t plat_mark[2];           /* 3C C3 once we run: tools/dossim finds DGROUP by it */
static uint16_t seed = 0x1234;
static uint8_t old_mode;

void (__interrupt __far *old_int8)(void);     /* (timer.asm chains to it) */
static void (__interrupt __far *old_int1b)(void);
static void (__interrupt __far *old_int23)(void);
static void (__interrupt __far *old_int24)(void);
static void (__interrupt __far *old_intf5)(void);
void __far timer_isr(void);     /* timer.asm */
void timer_setup(void);
static uint8_t no_fn, hooked, restored;

static void __interrupt __far no_break(void)
{
}

/* DOS's critical error (INT 24h): retry, rather than DOS's "Abort, Retry,
 * Ignore?" over the game. */
static void __interrupt __far crit_err(union INTPACK r)
{
    r.h.al = 1;
}

/* Without a FujiNet nothing answers INT F5h, and its vector may point
 * anywhere (on the PCjr it is left over from BASIC): every call gets an
 * error instead, so the game says so rather than crashing. What answers is FUJINET.SYS,
 * whose header is at the start of INT F5's segment: a block device with a
 * FAT BPB (attribute 2002h, 6020h or 6002h by release), its own entry
 * points, 1-26 units; loaded high, the segment can be past A000h. Or the
 * FujiNet card's ROM (an ISA or a PCjr sidecar card), which keeps "FUJIROM"
 * at 000Bh there (fujinet-config's system_isa_rom_present). */
static uint8_t have_fujinet(void)
{
    void __far *v = _dos_getvect(0xF5);
    uint16_t seg = FP_SEG(v);
    uint16_t attr;
    uint8_t units;
    if (!v || seg < 0x60)
        return 0;
    if (!_fmemcmp(MK_FP(seg, 0x0B), "FUJIROM", 7))
        return 1;
    attr = *(uint16_t __far *)MK_FP(seg, 4);
    units = *(uint8_t __far *)MK_FP(seg, 10);
    return (attr & 0xA000) == 0x2000
        && *(uint16_t __far *)MK_FP(seg, 6) && *(uint16_t __far *)MK_FP(seg, 8)
        && units && units <= 26;
}

static void __interrupt __far no_fujinet(union INTPACK r)
{
    r.w.ax = 'E';
    r.w.dx = 0;
}

uint8_t plat_net_probe(void)
{
    return !no_fn;
}

static void pit(uint16_t divisor)
{
    _disable();
    outp(0x43, 0x36);           /* channel 0, lo/hi, mode 3 */
    outp(0x40, divisor & 0xFF);
    outp(0x40, divisor >> 8);
    _enable();
}

/* The stack's low-water mark: what is unused now is filled with a pattern
 * (tools/dossim's `stack` finds how much stays untouched). */
extern unsigned _STACKLOW;

static void stack_fill(void)
{
    uint8_t here;
    uint8_t *p = (uint8_t *)_STACKLOW;
    while (p < &here - 64)
        *p++ = 0xA5;
}

void plat_init(void)
{
    union REGS r;

    stack_fill();
    r.h.ah = 0x0F;
    int86(0x10, &r, &r);
    old_mode = r.h.al;
    plat_pcjr = *(uint8_t __far *)MK_FP(0xF000, 0xFFFE) == 0xFD;

    seed ^= *(uint16_t __far *)MK_FP(0x40, 0x6C);   /* the BIOS tick count */
    old_int8 = _dos_getvect(0x08);
    old_int1b = _dos_getvect(0x1B);
    old_int23 = _dos_getvect(0x23);
    old_int24 = _dos_getvect(0x24);
    if (!have_fujinet()) {
        no_fn = 1;
        old_intf5 = _dos_getvect(0xF5);
        _dos_setvect(0xF5, no_fujinet);
    }
    _dos_setvect(0x1B, no_break);
    _dos_setvect(0x23, no_break);
    _dos_setvect(0x24, crit_err);
    hooked = 1;
    snd_init();
    _disable();
    timer_setup();
    _dos_setvect(0x08, (void (__interrupt __far *)())timer_isr);
    _enable();
    pit(PIT_TICK);
    input_init();
    scr_init();
    plat_mark[0] = 0x3C;        /* (any build: tools/dossim) */
    plat_mark[1] = 0xC3;
#ifdef BENCH
    bench_screen();
#endif
}

/* Everything back as DOS had it. */
void plat_restore(void)
{
    union REGS r;
    if (restored)
        return;
    restored = 1;
    if (hooked) {
        hooked = 0;
        snd_off();
        fb_off();
        pit(0);
        _dos_setvect(0x08, old_int8);
        _dos_setvect(0x1B, old_int1b);
        _dos_setvect(0x23, old_int23);
        _dos_setvect(0x24, old_int24);
        if (no_fn)
            _dos_setvect(0xF5, old_intf5);
    }
    r.h.ah = 0;
    r.h.al = old_mode;
    int86(0x10, &r, &r);
}

void plat_quit(void)
{
    nst_close();
    plat_restore();
    lobby_return();
    exit(0);
}

void frame_wait(void)
{
    static uint16_t seen;
    static uint8_t skipped;     /* passes since the last that waited */
    uint16_t d;
    d = *(volatile uint16_t *)&frame_count - seen;
    if (d > CATCH_UP) {         /* a stall (a disk read, an appkey): let it go */
        seen = frame_count - 1;
        d = 1;
    }
    seed += frame_count;
    scr_flush();                /* what was written this pass, on the screen */
    snd_tick();
    if (d >= 2 && skipped < MAX_SKIP) {
        ++skipped;
        ++seen;                 /* behind: the next pass at once */
        ++plat_late;
    } else {
        skipped = 0;
        while (*(volatile uint16_t *)&frame_count == seen)
            ;                   /* (the timer interrupt counts it) */
        ++seen;
    }
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
