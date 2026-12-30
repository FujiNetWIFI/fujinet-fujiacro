; p0.inc -- page 0: the boot, after a power-on or the console's RESET (which
; the cartridge's RAM, the rows, comes through). The VDC, RAM, PAL or not.

    PAGE_HEAD
    db e_boot&0FFh              ; entry 0 (fixed.inc: start)
e_boot:
    call vdc_reset
    call ram_clear
    call rows_clear
    call vdc_set
    clr a                       ; the interrupts
    mov t,a
    strt cnt
    en tcnti
    en i
    call pal_check
    ifdef SPIKE
    jmp spike
    endif
    GOTO PG_MENU,U_START

; ram_clear: external RAM to 0, KLAST and KEY to none, internal RAM $20-$3C
; to 0, every line blank, the sprites out of sight. Clobbers A, r0, r2.
ram_clear:
    mov r0,#0
    mov r2,#80h
    clr a
rcx_l:
    movx @r0,a
    inc r0
    djnz r2,rcx_l
    mov a,#0FFh
    xset KLAST
    xset KEY
    mov r0,#020h
    mov r2,#LIT+1-020h
    clr a
rci_l:
    mov @r0,a
    inc r0
    djnz r2,rci_l
    mov r0,#SLOTS
    mov r2,#ROWS
rcs_l:
    mov @r0,#S_BLANK
    inc r0
    djnz r2,rcs_l
    mov r0,#CURSX
    mov @r0,#SPR_OFF
    mov r0,#MOREX
    mov @r0,#SPR_OFF
    ret

; rows_clear: every row blank, white. Clobbers A, r0-r4.
rows_clear:
    mov r3,#30
rw_l:
    mov a,r3
    dec a
    call poke_slot
    mov r0,#FN_W_REGDATA
    mov r2,#COLS
    mov a,#CELL_SP
rw_c:
    movx @r0,a
    djnz r2,rw_c
    mov a,#C_WHITE<<1|C_WHITE<<5
    movx @r0,a
    mov a,#4
    movx @r0,a
    djnz r3,rw_l
    ret

; pal_check: a PAL console's frame is a third longer, so a frame of a tight
; loop counts more passes, the interrupts running as they always do; its
; counter is a line ahead, so the bands start a line later (fixed.inc
; TV_LINE). Clobbers A, r0-r6.
PALPASS equ 440                 ; (NTSC 323, PAL 566: TMP0, HK in the spike)
pal_check:
    mov r1,#FRAMES
    mov r3,#3                   ; two frames to settle; the third counts
pc_f:
    mov a,@r1
    mov r2,a
    mov r4,#0
    mov r5,#0
pc_l:                           ; 8 cycles a pass
    inc r4
    mov a,r4
    jnz pc_n
    inc r5
pc_n:
    mov a,@r1
    xrl a,r2
    jz pc_l
    djnz r3,pc_f
    mov a,r4                    ; (left for the rig to read)
    xset TMP0
    mov a,r5
    xset HK
    mov a,r4
    add a,#(10000h-PALPASS)&0FFh
    mov a,r5
    addc a,#(10000h-PALPASS)>>8
    jnc pc_x
    mov r2,#TV_LINE>>8
    mov a,#(TV_LINE+1)&0FFh
    call poke_at
    mov a,#256-(Y0+14-LEAD)-PAL_LATE
    call poke_b
    ret
pc_x:
    ret
    PGEND 900h

    org 900h
    include "vdcreset.inc"

; vdc_set: what stays put: the quads' and the top line's places, the sprites'
; shapes. Clobbers A, r0-r3.
TXMID   equ X0+64
vdc_set:
    mov a,#P1_VDC
    outl p1,a
    mov r0,#vdc_quad0+1
    mov a,#X0                   ; columns 0, 2, 4, 6
    movx @r0,a
    mov r0,#vdc_quad1+1
    mov a,#X0+64                ; 8 on
    movx @r0,a
    mov r0,#vdc_quad2+1
    mov a,#X0+8                 ; 1, 3, 5, 7
    movx @r0,a
    mov r0,#vdc_quad3+1
    mov a,#X0+72                ; 9 on
    movx @r0,a
    mov r0,#vdc_char0           ; the top line's: columns 0-7, 12-15
    mov r2,#12
    mov r3,#X0
vs_c:
    mov a,#Y0
    movx @r0,a
    inc r0
    mov a,r3
    movx @r0,a
    add a,#8
    mov r3,a
    inc r0
    mov a,#(GL_SP*8-Y0/2)&0FFh
    movx @r0,a
    inc r0
    clr a
    movx @r0,a
    inc r0
    mov a,r2
    xrl a,#5
    jnz vs_n
    mov r3,#X0+96
vs_n:
    djnz r2,vs_c
    mov a,#Y0+6*PITCH
    mov r0,#vdc_spr0_ctrl       ; the cursor: an underline
    movx @r0,a
    mov a,#Y0+6*PITCH
    mov r0,#vdc_spr1_ctrl       ; more below: an arrow
    movx @r0,a
    inc r0
    inc r0
    mov a,#C_WHITE<<3
    movx @r0,a
    mov r0,#vdc_spr0_shape+6
    mov a,#0FFh
    movx @r0,a
    inc r0
    movx @r0,a
    mov r1,#arrow&0FFh
    mov r0,#vdc_spr1_shape
    mov r2,#8
vs_a:
    mov a,r1
    movp a,@a
    movx @r0,a
    inc r0
    inc r1
    djnz r2,vs_a
    mov a,#P1_MAIN
    outl p1,a
    ret
arrow:  db 00h,00h,00h,7Ch,38h,10h,00h,00h
    PGEND 0A00h

    org 0A00h
    include "poke.inc"
    ifdef SPIKE
; the timing test: every slot filled, two colours, the lines full
spike:
    mov r3,#30
sk_r:
    mov a,r3
    dec a
    call poke_slot
    mov r0,#FN_W_REGDATA
    mov r2,#16
    mov r4,#0
sk_c:
    mov a,r3
    add a,r4
    add a,#13
    anl a,#1Fh
    add a,#13
    rl a
    rl a
    movx @r0,a
    inc r4
    djnz r2,sk_c
    mov a,r3
    anl a,#3
    inc a
    rl a
    orl a,#C_CYAN<<5
    movx @r0,a
    mov a,r3
    anl a,#7
    jnz sk_n
    mov a,#8
sk_n:
    movx @r0,a
    djnz r3,sk_r
    mov r0,#SLOTS
    mov r2,#ROWS
    mov r3,#4
sk_s:
    mov a,r3
    mov @r0,a
    add a,#4
    mov r3,a
    inc r0
    djnz r2,sk_s
    mov r0,#CURSX
    mov @r0,#X0+24
    inc r0
    mov @r0,#C_YELLOW<<3
    mov r0,#MOREX
    mov @r0,#X0+120
sk_l:
    mov r4,#0                   ; something for the interrupts to cut into
    call sk_z
    djnz r4,sk_l
    jmp sk_l
sk_z:
    clr a
    xget 0
    ret
    endif
    PGEND 0B00h

    PAGE_TAIL
