; fixed.inc -- the fixed half, $400-$7FF: the display, the rows it shows,
; page switching, POKE.
;
; The 8244 has 28 character objects: a screen of text is the four quads,
; interleaved into 16 columns and set down again for each of ROWS lines by a
; line-counter interrupt, in the blanked gap under the line before (object
; registers take writes only while the foreground is off). FujiNet netcat's
; engine, with two colours a line. The twelve single characters are the top
; line's letters and clock, each its own colour (the main program sends the
; vblank one a frame: HREG).
;
; The 8048 holds A11 at 0 for a whole interrupt routine, so all of it runs
; below $800, and MOVP reads the page the code is in: the rows are here, in
; cartridge RAM, ten a page beside a copy of the writer. A cell holds 4 x its
; glyph. The VDC adds Y/2 to a character's pointer while it draws, so the
; register wants glyph*8 - Y/2, nine bits; with r5 = -Y/4, `add a,r5 / clr c /
; rlc a` is that, the low byte in A, bit 8 in C, and the control byte is
; colour<<1 + C.
;
; The next line is made ready right after a line is set down (prep), where
; time is plenty. Bank 1 between two bands: r1 the row's place in its page,
; r2 pairs of cells in the first colour, r3 pairs in the second and the page
; (bits 6 and 7: $40 page 5, $80 6, $C0 7), r4 the colours (first<<1 +
; second<<5), r5 -Y/4. r6 is P1, r7 A while in here; r0 is scratch.
;
; Assembled into every page's build; build.sh checks they agree.

    org 400h
    jmp start                   ; $400 reset
    jmp vbl_isr                 ; $402 external IRQ: the VDC's vblank
; tim_isr, $404: a line has ended (the counter ticks once a line). The
; counter first, plus what it has counted since, so that a late band does not
; make the next one late.
tim_isr:
    sel rb1
    mov r7,a
    mov a,t
    add a,#256-PITCH
    mov t,a
    in a,p1
    mov r6,a
    mov a,#P1_VDC
    outl p1,a
    mov r0,#vdc_control
    clr a
    movx @r0,a
row_go:
    mov a,r3
    jb7 rg_hi
    jmp wr5
rg_hi:
    jb6 rg_7
    jmp wr6
rg_7:
    jmp wr7

band_out:                       ; the line is down: show it
    ifdef PADN                  ; (a timing test: build.sh PADN=n adds 2+2n)
    mov r2,#PADN
    djnz r2,$
    endif
    mov r0,#vdc_control
    mov a,#CTL_ON
    movx @r0,a
    mov a,r5
    add a,#256-PITCH/4
    mov r5,a
prep:                           ; line LNO's row made ready
    mov r0,#LNO
    mov a,@r0
    inc @r0
    add a,#SLOTS
    mov r0,a
    xrl a,#SLOTS+ROWS
    jz pr_last
    mov a,@r0
    mov r3,#40h
    add a,#256-10
    jnc pr_k
    mov r3,#80h
    add a,#256-10
    jnc pr_k
    mov r3,#0C0h
    add a,#256-10
pr_k:
    add a,#10                   ; k, of ten: its row is at 18k
    rl a
    mov r1,a
    rl a
    rl a
    rl a
    add a,r1
    mov r1,a
    add a,#R_COL
    call row_get
    mov r4,a
    mov a,r1
    add a,#R_PAIRS
    call row_get
    mov r2,a
    cpl a
    add a,#9                    ; 8 - it
    orl a,r3
    mov r3,a
    mov a,r5                    ; line 0 at once
    add a,#Y0/4
    jz row_go
pr_x:
    mov a,r6
    outl p1,a
    mov a,r7
    retr
pr_last:                        ; no more bands: the vblank sets the counter
    mov t,a                     ; before 256 lines have gone
    mov r0,#QUIET
    inc @r0
    jmp pr_x
row_get:                        ; A = byte A of page r3. Clobbers r2.
    mov r2,a
    mov a,r3
    jb7 rt_hi
    jmp g5
rt_hi:
    jb6 rt_7
    jmp g6
rt_7:
    jmp g7

; vbl_isr: once a frame. The counter counts the lines of the picture only, so
; it is set right anywhere in the blank.
vbl_isr:
    sel rb1
    mov r7,a
    in a,p1
    mov r6,a
    mov a,#P1_VDC
    outl p1,a
    mov r0,#vdc_status
    movx a,@r0                  ; reading the status drops the IRQ
TV_LINE:                        ; (page 0 changes this for a PAL console)
    mov a,#256-(Y0+14-LEAD)
    mov t,a
    mov r0,#vdc_control
    clr a
    movx @r0,a
    mov r0,#FRAMES
    inc @r0
    mov r1,#SNDCNT              ; the sound: over when it gets to 0
    mov a,@r1
    jz vb_s
    dec a
    mov @r1,a
    jnz vb_s
    mov r0,#vdc_soundctrl
    movx @r0,a
vb_s:
    inc r1                      ; HREG: one of the top line's characters
    mov a,@r1
    jz vb_h
    mov r0,a
    clr a
    mov @r1,a
    inc r1
    mov a,@r1
    movx @r0,a
    inc r0
    inc r1
    mov a,@r1
    movx @r0,a
vb_h:
    mov r1,#CURSX               ; the cursor, and the arrow under the chat
    mov r0,#vdc_spr0_ctrl+1
    mov a,@r1
    movx @r0,a
    inc r0
    inc r1
    mov a,@r1
    movx @r0,a
    inc r1
    mov r0,#vdc_spr1_ctrl+1
    mov a,@r1
    movx @r0,a
    mov r5,#(256-Y0/4)&0FFh
    mov r0,#LNO
    mov @r0,#0
    jmp prep

; start: a console RESET does not reset the cartridge, so the page mapped and
; the fixed half survive it; the boot (page 0) puts back what it needs.
start:                          ; (a reset leaves interrupts off, the counter
    mov a,#P1_MAIN              ; stopped)
    outl p1,a
    clr a
    call sel_page
st_boot:
    jmp 800h                    ; page 0's entry 0 (A = 0)

; sel_page: map page A at $800-$F1F. Main program, P1 = P1_MAIN.
; Clobbers A, r0, r1.
sel_page:
    mov r1,a
    mov r0,#CURPG
    movx @r0,a
    mov r0,#FN_W_REGSEL
    mov a,#FN_REG_CODEBANK
    movx @r0,a
    inc r0
    mov a,r1
    movx @r0,a
    ret

; farcall: entry A of page r7, then the caller's page back. From a page:
;     mov r7,#PG_x / mov a,#E_y / FCALL farcall
; One level: an entry it runs may not farcall. Results come back in r2-r5 or
; external RAM (A and r0, r1, r6 are spent getting home). Clobbers r6.
farcall:
    mov r6,a
    mov r0,#CURPG
    movx a,@r0
    mov r0,#OLDPG
    movx @r0,a
    mov a,r7
    call sel_page
    mov a,r6
    call 800h                   ; the page's dispatcher (page.inc)
    sel mb0
    mov r0,#OLDPG
    movx a,@r0
    jmp sel_page

; p4_get: A = byte A of this page (by FCALL).
p4_get:
    movp a,@a
    ret
FBUF:                           ; the frame coming in (net.inc)
FBLEN   equ 500h-FBUF           ; (the rest of the page: a room's record, to
    ifndef PADN
    if FBLEN<24                 ; its people)
    error "fixed.inc: FBUF"
    endif
    endif
    if $ > 500h
    error "fixed.inc: page $4"
    endif

; ===========================================================================
; WRITER: the row at r1 of this page at Y = -4 x r5. About 340 cycles.
WRITER  macro wr,wl,wd,g,{GLOBALSYMBOLS}
g:                              ; A = byte r2 of this page
    mov a,r2
    movp a,@a
    ret
wr:
    mov a,r5
    cpl a
    inc a
    rl a
    rl a
    mov r0,#vdc_quad0           ; Y, once a quad (its characters share it)
    movx @r0,a
    mov r0,#vdc_quad1
    movx @r0,a
    mov r0,#vdc_quad2
    movx @r0,a
    mov r0,#vdc_quad3
    movx @r0,a
    mov r0,#vdc_quad0+2
wl:                             ; the even columns are quads 0 and 1's, the
    mov a,r1                    ; odd ones 2 and 3's
    movp a,@a
    inc r1
    add a,r5
    clr c
    rlc a
    movx @r0,a
    inc r0
    clr a
    addc a,r4
    movx @r0,a
    mov a,r0
    add a,#1Fh
    mov r0,a
    mov a,r1
    movp a,@a
    inc r1
    add a,r5
    clr c
    rlc a
    movx @r0,a
    inc r0
    clr a
    addc a,r4
    movx @r0,a
    mov a,r0
    add a,#0E3h
    mov r0,a
    djnz r2,wl
    mov a,r3                    ; the second colour's
    anl a,#0Fh
    jz wd
    mov r2,a
    clr a
    mov r3,a
    mov a,r4
    swap a
    mov r4,a
    jmp wl
wd:
    jmp band_out
    endm

BLANKROW macro
    db COLS dup (CELL_SP)
    db C_WHITE<<1|C_WHITE<<5,4
    endm

    org 500h
    rept 10
    BLANKROW
    endm
    WRITER wr5,wr5_l,wr5_d,g5
P5_END:
    if $ > 600h
    error "fixed.inc: page $5"
    endif

    org 600h
    rept 10
    BLANKROW
    endm
    WRITER wr6,wr6_l,wr6_d,g6
P6_END:
    if $ > 700h
    error "fixed.inc: page $6"
    endif

    org 700h
    rept 9
    BLANKROW
    endm
    if $<>700h+MISCAT
    error "fixed.inc: S_MISC"
    endif
    db ROWLEN dup (0)
    WRITER wr7,wr7_l,wr7_d,g7
P7_END:
    if $ > 800h
    error "fixed.inc: page $7"
    endif
