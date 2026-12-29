/*
 * plat.c -- CoCo 1/2 and CoCo 3 start-up and the 60 Hz clock (FujiNet
 * Golf's).
 *
 * The clock is the VDG's field sync interrupt (PIA0 CB1), counted by
 * irq_isr. BASIC's ROMs stay in (the FujiNet's DriveWire is there), but its
 * interrupt handler is not called: nothing of BASIC's runs again, and
 * RESET is a cold start. DriveWire masks interrupts while it talks to the
 * FujiNet, so a jiffy can go uncounted then. When a pass took longer than a
 * jiffy, frame_wait returns at once.
 */
#include "cocoplat.h"
#include "acro.h"
#include "input.h"
#include "plat.h"
#include "sound.h"
#include "scr.h"
#include "nstrans.h"

#define CATCH_UP 30             /* jiffies behind: past this (a stall), let them go */

uint16_t frame_count;
static uint16_t seed = 0x1234;
uint8_t hz_five;                /* a 50 Hz machine: fields till the one that counts twice */

/* The keyboard, scanned here 60 times a second so that no key press is
 * missed however long the game's own pass takes (input.c reads these):
 * kb_rows[c] is column c's rows (1 = down, joystick buttons masked out),
 * and each key that went down is queued as column * 8 + row, + $80 with
 * SHIFT down. */
uint8_t kb_rows[8], kb_prev[8];
uint8_t kb_q[8], kb_head, kb_tail;
static uint8_t kb_shift;        /* $80: SHIFT is down */
static uint8_t kb_any;          /* a key was down at the last scan */

/* The IRQ: on the field sync count a frame and scan the keyboard; clear
 * whichever PIA0 flag brought us here. */
interrupt asm void irq_isr(void)
{
    asm {
        lda     $FF03
        lbpl    irq_hsync
        lda     $FF02           ; clears the field sync flag
        ldd     _frame_count
        addd    #1
        tst     _hz_five        ; 50 fields a second: every fifth is two jiffies
        beq     irq_cnt
        dec     _hz_five
        bne     irq_cnt
        addd    #1
        pshs    a
        lda     #5
        sta     _hz_five
        puls    a
irq_cnt
        std     _frame_count
        ; the keyboard: rows low with no column driven are joystick buttons
        lda     #$FF
        sta     $FF02
        lda     $FF00
        coma
        anda    #$7F
        pshs    a               ; 0,s: the buttons
        clr     $FF02           ; every column low: no key down now nor at the last
        lda     $FF00           ;  scan, and the rows have nothing new (most jiffies)
        coma
        anda    #$7F
        cmpa    ,s
        bne     irq_scan
        tst     _kb_any
        bne     irq_scan
        leas    1,s
        lda     #$FF
        sta     $FF02
        lbra    irq_out
irq_scan
        lda     #$7F            ; SHIFT (column 7, row 6) first: the others are
        sta     $FF02           ;  queued with it
        lda     $FF00
        coma
        anda    #$40
        asla
        sta     _kb_shift
        leax    _kb_rows,pcr
        leay    _kb_prev,pcr
        ldb     #$FE            ; column 0 low
        clr     ,-s             ; 0,s: column; 1,s: buttons
@col
        stb     $FF02
        lda     $FF00
        coma
        anda    #$7F
        pshs    b
        ldb     2,s
        comb
        pshs    b
        anda    ,s+             ; not the buttons
        puls    b
        sta     ,x
        eora    ,y              ; changed ...
        anda    ,x              ; ... and down now: pressed
        beq     @same
        pshs    b,x,y
        ldb     5,s             ; the column
        aslb
        aslb
        aslb
@bit
        lsra
        bcc     @nobit
        pshs    a,b
        lda     _kb_head
        leax    _kb_q,pcr
        orb     _kb_shift
        stb     a,x             ; queue column * 8 + row
        inca
        anda    #7
        cmpa    _kb_tail
        beq     @full
        sta     _kb_head
@full
        puls    a,b
@nobit
        incb
        tsta
        bne     @bit
        puls    b,x,y
@same
        lda     ,x+
        sta     ,y+
        inc     ,s
        orcc    #$01            ; next column low
        rolb
        bcs     @col
        leas    2,s
        lda     #$FF
        sta     $FF02
        leax    _kb_rows,pcr    ; any down?
        clra
        ldb     #8
irq_or
        ora     ,x+
        decb
        bne     irq_or
        sta     _kb_any
        bra     irq_out
irq_hsync
        lda     $FF00           ; (not enabled; clear it anyway)
irq_out
    }
}

static void irq_init(void)
{
    asm {
        orcc    #$50
        lda     #$7E            ; JMP irq_isr at the RAM vector ($010C)
        sta     $010C
        leax    _irq_isr,pcr
        stx     $010D
        lda     $FF01           ; PIA0 CA1 (hsync) interrupt off
        anda    #$FE
        sta     $FF01
        lda     $FF03           ; CB1 (field sync) on, falling edge
        ora     #$01
        anda    #$FD
        sta     $FF03
        lda     $FF02
        andcc   #$EF            ; IRQ on (FIRQ stays off)
    }
}

/* The field rate, 60 or 50 (a PAL machine): a loop of 13 cycles counted
 * from one field sync to the next, less the IRQ's time (MAME: a CoCo 1/2
 * 1138 at 60, about 1355 at 50; a CoCo 3 2285 and 2724) */
static uint16_t hz_n;
#ifdef COCO3
#define HZ_50 2500
#else
#define HZ_50 1250
#endif

static void hz_measure(void)
{
    asm {
        ldx     #0
        lda     _frame_count+1
hz_a    cmpa    _frame_count+1  ; (a field sync first)
        beq     hz_a
        lda     _frame_count+1
hz_b    leax    1,x
        cmpa    _frame_count+1
        beq     hz_b
        stx     _hz_n
    }
    hz_five = hz_n > HZ_50 ? 5 : 0;
}

void plat_init(void)
{
    *(volatile uint8_t *)0x0071 = 0;    /* RESET: a cold start (our IRQ is not BASIC's) */
#ifdef COCO3
    *(volatile uint8_t *)0xFFD9 = 0;    /* 1.79 MHz (HDB-DOS has it on already) */
#endif
    irq_init();
    hz_measure();
    snd_init();
    input_init();
    scr_init();
}

void plat_quit(void)
{
}

void frame_wait(void)
{
    static uint16_t seen;
    uint16_t d = frame_count - seen;
    if (d > CATCH_UP) {         /* a stall (an appkey, a socket opened): let it go */
        seen = frame_count - 1;
        d = 1;
    }
    seed += frame_count;
    snd_tick();
    if (d < 2)
        snd_idle((uint8_t)seen);        /* the wait for the jiffy, with the sound in it */
    ++seen;
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
