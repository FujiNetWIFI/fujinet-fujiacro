; snd.inc -- page 6: the sound. A cue is a list of steps, a pattern of the
; chip's 24 bits, its frames, its volume (tools/o2/mksnd.py); SNDQ asks for
; one (SND_*), then says which step is next (from NCUES1 on). The vblank
; counts a step's frames down (fixed.inc), the main loop comes by here once a
; frame. (FujiBarrage's.)

    PAGE_HEAD
    db e_step&0FFh              ; S_STEP: the cue asked for, or its next step
e_step:
    xget SNDQ
    jz st_x
    mov r3,a
    add a,#100h-NCUES1
    jc st_next
    xtst FLG,FL_MUTE
    jnz st_none
    mov a,r3                    ; a new one
    add a,#(CUES-1)&0FFh
    call s9_get
    mov r3,a
    jmp st_load
st_none:
    clr a
    xset SNDQ
st_x:
    ret
st_next:
    mov r1,#SNDCNT              ; the last step's last frame?
    mov a,@r1
    jz st_load
    dec a
    jnz st_x
st_load:
    mov a,r3
    add a,#(STEPS-NCUES1)&0FFh
    mov r2,a
    call s9_get
    jz st_end
    mov r4,a                    ; pattern and frames
    inc r3
    mov a,r3
    xset SNDQ
    mov a,r2
    add a,#(CTRLS-STEPS)&0FFh
    call se_get
    mov r5,a                    ; the control register
    mov a,r4
    swap a
    anl a,#0Fh
    mov r2,a
    rl a
    add a,r2
    add a,#PATS&0FFh
    mov r2,a
    mov a,#P1_VDC
    outl p1,a
    mov r0,#vdc_sound0
    mov r3,#3
st_p:
    mov a,r2
    call s9_get
    movx @r0,a
    inc r0
    inc r2
    djnz r3,st_p
    mov r0,#vdc_soundctrl
    dis i                       ; (a vblank between the two would stop it, or
    mov a,r5                    ; never)
    movx @r0,a
    mov a,r4
    anl a,#0Fh
    inc a
    mov r1,#SNDCNT
    mov @r1,a
    en i
    mov a,#P1_MAIN
    outl p1,a
    ret
st_end:
    clr a
    xset SNDQ
    mov r1,#SNDCNT
    mov @r1,a
    mov a,#P1_VDC
    outl p1,a
    clr a
    mov r0,#vdc_soundctrl
    movx @r0,a
    mov a,#P1_MAIN
    outl p1,a
    ret
    PGEND 900h

    org 0900h
s9_get:
    movp a,@a
    ret
    include "gcues.inc"
    PGEND 0A00h

    org 0E00h
se_get:
    movp a,@a
    ret
    include "gctrl.inc"         ; CTRLS

    PAGE_TAIL
