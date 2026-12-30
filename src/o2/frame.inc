; frame.inc -- a frame, in the pages that wait for one (menu.inc, play.inc):
; to the end of the picture, the keyboard and the stick, the link, the sound.

; frame: KEY (K_NONE: none), JOYEV (J_*: pressed, or held and again; J_HELD:
; a key is held), the server's frames used. The keyboard scan needs
; the stretch with no line of text due. Clobbers A, r0-r7, F0, F1.
J_DIRS    equ J_UP|J_DOWN|J_LEFT|J_RIGHT
REP_FIRST equ 20                ; frames until it repeats; and then each
REP_NEXT  equ 6
frame:
    mov r1,#QUIET
    mov a,@r1
    mov r2,a
fr_w:
    mov a,@r1
    xrl a,r2
    jz fr_w
    call key_poll
    call joy_poll
    xget JOY                    ; held: again after REP_FIRST frames, then
    anl a,#J_DIRS|J_HELD        ; each REP_NEXT
    jz fr_net
    mov r5,a
    xget JOYEV
    anl a,#J_DIRS|J_HELD
    jz fr_rep
    xoff JOYEV,J_HELD           ; (a key's first time is KEY)
    mov a,#REP_FIRST
    xset REP
    jmp fr_net
fr_rep:
    xget REP
    dec a
    movx @r0,a
    jnz fr_net
    mov a,#REP_NEXT
    movx @r0,a
    xget JOYEV
    orl a,r5
    movx @r0,a
fr_net:
    xget NLINK
    jz fr_snd
    FARC PG_NET,N_STEP
    mov r1,#FRDY
    mov a,@r1
    jz fr_snd
    FARC PG_CHAT,V_APPLY
fr_snd:
    FARC PG_SND,S_STEP
    ret

; joy_poll: the left stick into JOY, what was pressed since last time into
; JOYEV. The keyboard scanner shares P2 with the program address, so only the
; BIOS's own code can read it ($38F getjoystick: R1 = stick; R3 up/down,
; R2 left/right as $FF/$01, F0 the button). The interrupts save and restore
; P1, so the stick's P1 survives them. Clobbers A, r0-r4, F0.
joy_poll:
    mov a,#P1_JOY
    outl p1,a
    mov r1,#0
    FCALL getjoystick
    mov a,#P1_MAIN
    outl p1,a
    clr a
    mov r4,a
    jf0 jp_fire
    jmp jp_v
jp_fire:
    mov r4,#J_FIRE
jp_v:
    mov a,r3
    jz jp_h
    jb7 jp_up
    mov a,r4
    orl a,#J_DOWN
    mov r4,a
    jmp jp_h
jp_up:
    mov a,r4
    orl a,#J_UP
    mov r4,a
jp_h:
    mov a,r2
    jz jp_done
    jb7 jp_left
    mov a,r4
    orl a,#J_RIGHT
    mov r4,a
    jmp jp_done
jp_left:
    mov a,r4
    orl a,#J_LEFT
    mov r4,a
jp_done:
    xget KEY                    ; (key_poll's: a key is held)
    jb7 jp_key
    jmp jp_put
jp_key:
    inc a
    jz jp_put
    mov a,r4
    orl a,#J_HELD
    mov r4,a
jp_put:
    xget JOY                    ; JOYEV = what is new
    cpl a
    anl a,r4
    xset JOYEV
    mov a,r4
    xset JOY
    ret

; key_poll: KEY = a key pressed since the last call (K_NONE: none;
; K_HELD + key: it still is). The BIOS scans the matrix (readkey: A = a new key 0-47, $C0 + key while it is
; held, $FF none). It keeps the last key in bank 0's r7 and comes back in
; bank 1. Call it in the quiet stretch (frame): it holds the vblank off
; for up to ~400 cycles while it debounces, and runs in register bank 1,
; which a band interrupt would trample. Clobbers A, r0-r7.
key_poll:
    mov r0,#KLAST
    movx a,@r0
    mov r7,a
    FCALL readkey
    sel rb0
    mov r6,a
    mov a,r7
    mov r0,#KLAST
    movx @r0,a
    mov a,r6
    mov r0,#KEY
    movx @r0,a
    ret
