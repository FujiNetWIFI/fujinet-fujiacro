;
; dsp.s -- the display's interrupts (FujiNet Golf's text screen): 24 rows
; of ANTIC 2, each its own colours from the rw_* tables, loaded by a DLI on
; the row before.
;
; A DLI's stores must fall in the blank between two lines, and the way there
; is a store to WSYNC by cycle 103: so it comes first, after nothing but a
; PHA. No CLI in a DLI: it may have interrupted the serial port's IRQ
; handler before that took its byte, and the byte would be stored twice.
;
; The VBI stays short: IRQs go back on first unless it came in over an IRQ
; handler; it writes the registers the OS's second stage would copy, and
; skips that stage (CRITIC).
;
        .export _key_raw, _key_n
        .export _dsp_init, _dsp_dma, _dl_text, _rw_c1, _rw_c2
        .import _snd_vbi
        .constructor clrlow, 30

        .include "hw.inc"

ROWS    = 24

        .segment "PMGFREE"
_dl_text: .res 32
_rw_c1:  .res ROWS      ; each row's text brightness, background
_rw_c2:  .res ROWS
nx_c1:   .res 1
nx_c2:   .res 1

        .segment "ZEROPAGE"
dli_idx: .res 1         ; the row the next DLI loads

        .segment "BSS2"
_key_raw:   .res 8      ; the keys pressed since input.c looked (CH codes)
_key_n:     .res 1
_dsp_dma:   .res 1      ; SDMCTL: 0 while a screen is built

        .code

; Low memory ($0480-$09FF: LOWBSS, BSS2) holds variables cc65 doesn't
; clear; picoboot used part of it while loading.
clrlow: lda     #0
        tax
@a:     sta     $0480,x
        sta     $0580,x
        sta     $0680,x
        sta     $0780,x
        sta     $0880,x
        inx
        bne     @a
        ldx     #$7F
@b:     sta     $0980,x
        dex
        bpl     @b
        rts

; void dsp_init(void)
_dsp_init:
        lda     #0
        sta     NMIEN
        lda     #<tdli
        sta     VDSLST
        lda     #>tdli
        sta     VDSLST+1
        lda     #6              ; immediate VBI
        ldy     #<vbi
        ldx     #>vbi
        jsr     SETVBV
        lda     #$C0
        sta     NMIEN
        rts

tdli:   pha
        sta     WSYNC
        lda     nx_c2
        sta     COLPF2
        lda     nx_c1
        sta     COLPF1
        txa
        pha
        jsr     prep
        pla
        tax
        pla
        rti

prep:   ldx     dli_idx
        inx
        stx     dli_idx
        cpx     #ROWS
        bcc     @ok
        ldx     #ROWS-1
@ok:    lda     _rw_c1,x
        sta     nx_c1
        lda     _rw_c2,x
        sta     nx_c2
        rts

vbi:    tsx                     ; the stack: Y X A P PCL PCH
        lda     $0104,x
        and     #$04
        bne     @irq
        cli
@irq:   lda     #0
        sta     ATRACT
        sta     dli_idx
        sta     COLBK
        sta     PRIOR
        sta     GPRIOR
        sta     GRACTL
        lda     _dsp_dma
        sta     SDMCTL
        sta     DMACTL
        lda     #<_dl_text
        sta     DLISTL
        lda     #>_dl_text
        sta     DLISTL+1
        lda     _rw_c1          ; (the shadows too: an OS may copy them in its first stage)
        sta     COLPF1
        sta     COLOR1
        lda     _rw_c2
        sta     COLPF2
        sta     COLOR2
        jsr     prep
        jsr     _snd_vbi
        lda     CH              ; a key: kept, however long the game's pass is
        cmp     #$FF
        beq     @nk
        ldx     _key_n
        cpx     #8
        bcs     @nk
        sta     _key_raw,x
        inc     _key_n
        lda     #$FF
        sta     CH
@nk:    lda     KEYDEL          ; the keyboard's debounce, stage 2's job
        beq     @kd
        dec     KEYDEL
@kd:    lda     #1              ; no stage 2 (see above)
        sta     CRITIC
        jmp     SYSVBV
