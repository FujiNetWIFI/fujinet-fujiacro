; menu.inc -- page 5: the title, the name, the rooms, and getting into one.
; The appkeys (the lobby's, or ours from last time) say who we are and which
; room; without them, the title, the name and the list of rooms. Leaving a
; room goes back to the rooms. (As src/intv/main.bas, menus.bas.)
;
; A menu's line n is slot S_TEXT + n: the chat has nothing there yet.

    PAGE_HEAD
    db u_start&0FFh             ; U_START: from the boot
    db u_lost&0FFh              ; U_LOST: the link dropped while playing
    db u_error&0FFh             ; U_ERROR: the server would not have us (NEVT)
    db u_leave&0FFh             ; U_LEAVE: CLR, twice
KH_NAME equ 1
; WAITF: n frames. ASK_ENT: PRESS ENT, on the last line, and until it is, or
; the button. (Macros: a frame is six calls deep, and the interrupts have two
; of the stack's eight.) Clobber A, r0-r7.
WAITF   macro n
    mov a,#n
    xset MWAIT
lwait:
    call frame
    xget MWAIT
    dec a
    movx @r0,a
    jnz lwait
    endm
ASK_ENT macro
    mov r3,#6
    mov r1,#t_ent&0FFh
    call say
lask:
    call frame
    xget KEY
    xrl a,#KC_ENT
    jz lgot
    xget JOYEV
    jb4 lgot
    jmp lask
lgot:
    endm
KH_ROOM equ 2
u_start:
    mov a,#1
    xset TRIES
    FARC PG_CTL,K_LOAD
    mov a,r2
    xset TMP0
    call my_id
    xget TMP0
    xrl a,#KH_NAME|KH_ROOM
    jz join
title:
    call clear
    mov r3,#0
    mov r1,#t_fuji&0FFh
    call say
    mov r3,#1
    mov r1,#t_game&0FFh
    call say
    mov r3,#3
    mov r1,#t_race&0FFh
    call say
    mov r3,#4
    mov r1,#t_racc&0FFh
    call say
    mov r3,#5
    mov r1,#t_couch&0FFh
    call say
    ASK_ENT
    call my_id                  ; (when a button was pressed: that is chance)
    mov a,#SND_DEAL
    xset SNDQ
    mov r2,#MYNAME
    FCALL g7
    jz tt_name
    jmp rooms
tt_name:
    jmp name
u_leave:                        ; the seat given up, if the link takes it
    xorb NFLAG,NF_BYE            ; soon
    WAITF 20
    jmp leave
u_error:
    jmp refused
u_lost:
    FARC PG_CTL,C_CLOSE
    call clear
    mov r3,#2
    mov r1,#t_lost&0FFh
    call say
    mov r3,#4
    mov r1,#t_again&0FFh
    call say
    WAITF 120
    mov a,#5
    xset TRIES
; join: into ROOM.
join:
    call clear
    mov r3,#3
    mov r1,#t_join&0FFh
    call say
    FARC PG_CTL,C_OPEN
    mov a,r2
    jnz jn_open
    jmp jn_no
jn_open:
    FARC PG_NET,N_INIT
    FARC PG_CHAT,V_RESET
    call clear                  ; (V_RESET drew the chat's lines)
    mov r3,#3
    mov r1,#t_join&0FFh
    call say
    xorb NFLAG,NF_HELLO
    jmp jn_l

; no_answer: says so, waits for ENT, and to the title; or if it was a room
; (TRIES 0) to the list.
no_answer:
    FARC PG_CTL,C_CLOSE
    call clear
    mov r3,#2
    mov r1,#t_noans&0FFh
    call say
    mov r3,#3
    mov r1,#t_server&0FFh
    call say
    jmp na_ask
    PGEND 0900h

; ===========================================================================
    org 0900h
    include "frame.inc"
    PGEND 0A00h

; ===========================================================================
    org 0A00h
jn_l:
    call frame
    clr a                       ; (the talk that was is silent)
    xset SNDQ
    xget NEVT
    jnz jn_evt
    xget KEY
    xrl a,#KC_CLR
    jz leave
    xtst FLG,FL_FRESH
    jnz jn_l
    mov a,#5
    xset TRIES
    GOTO PG_PLAY,M_PLAY
jn_evt:
    dec a
    jnz refused
jn_no:                          ; no answer: a while longer, after a cut
    xget TRIES
    dec a
    movx @r0,a
    jz jn_fail
    WAITF 60
    jmp join
jn_fail:                        ; (TRIES 0)
    jmp no_answer

; refused: NEVT - 1 is why.
refused:
    call clear
    mov r3,#1
    mov r1,#t_says&0FFh
    call say
    xget NEVT
    xrl a,#ERR_NO_ROOM+1
    mov r3,#3
    jz rf_room
    mov r1,#t_old&0FFh
    call say2
    jmp rf_1
rf_room:
    mov r1,#t_noroom&0FFh
    call say
rf_1:
    ASK_ENT

; leave: the rooms again.
leave:
    FARC PG_CTL,C_CLOSE
    FARC PG_CTL,K_EMPTY

; rooms: the server's list: pick one.
rooms:
    call clear
    mov r3,#3
    mov r1,#t_ask&0FFh
    call say
    FARC PG_CTL,C_OPEN
    mov a,r2
    jz rm_none
    FARC PG_NET,N_INIT
    clr a
    xset RCOUNT
    xset RGOT
    xset RCUR
    xorb NFLAG,NF_ROOMS
rm_w:
    call frame
    xget NEVT
    jnz rm_none
    xget RGOT
    jz rm_w
    mov r1,a
    xget RCOUNT
    xrl a,r1
    jnz rm_w
    jmp rm_show
rm_none:
    mov a,#1
    xset TRIES
    jmp no_answer
t_get2:
    movp a,@a
    ret
    include "charset.inc"
t_what:  db 2,YEL,"WHO ARE YOU?",0FFh
t_then:  db 1,CYN,"THEN PRESS ENTER"
t_old:   db 0,WHT,"UPDATE FUJIACRO",0FFh
    charset
    PGEND 0B00h

; ===========================================================================
    org 0B00h
rm_show:
    call clear
    mov r3,#0
    mov r1,#t_rooms&0FFh
    call say
    mov r3,#6
    mov r1,#t_pick&0FFh
    call say
    xget RCOUNT
    mov r2,a
    mov r1,#SLOTS+1
    mov a,#S_TEXT+1
rs_l:
    mov @r1,a
    inc r1
    inc a
    djnz r2,rs_l
    mov r5,#1                   ; the first is the one picked
    call mark
rs_f:
    call frame
    xget NEVT
    jnz rs_lost
    xget KEY
    xrl a,#KC_ENT
    jz rs_got
    xrl a,#KC_ENT!KC_CLR
    jz rs_out
    xget JOYEV
    jb4 rs_got
    jb0 rs_up
    jb1 rs_down
    jmp rs_f
rs_lost:
    jmp rm_none
rs_out:
    FARC PG_CTL,C_CLOSE
    jmp title
rs_up:
    xget RCUR
    jz rs_f
    mov r5,#0
    call mark
    xget RCUR
    dec a
    jmp rs_new
rs_down:
    xget RCOUNT
    dec a
    mov r1,a
    xget RCUR
    xrl a,r1
    jz rs_f
    mov r5,#0
    call mark
    xget RCUR
    inc a
rs_new:
    movx @r0,a
    mov r5,#1
    call mark
    mov a,#SND_TICK
    xset SNDQ
    jmp rs_f
rs_got:                         ; its id is ROOM
    xget RCUR
    mov r3,#(S_ROOMS-20)*ROWLEN
    mov r2,a
    jz rg_c
rg_a:
    mov a,r3
    add a,#ROWLEN
    mov r3,a
    djnz r2,rg_a
rg_c:
    mov a,#S_MISC
    call poke_slot
    mov r4,#ROOM_LEN
    mov r0,#FN_W_REGDATA
rg_l:
    mov a,r3
    mov r2,a
    FCALL g7
    movx @r0,a
    inc r3
    djnz r4,rg_l
    FARC PG_CTL,C_CLOSE
    FARC PG_CTL,K_ROOM
    mov a,#1
    xset TRIES
    jmp join

; mark: room RCUR's line: picked (r5 1) or not. Clobbers A, r0-r2.
mark:
    xget RCUR
    add a,#S_TEXT+1
    call poke_slot
    mov a,r5
    jz mk_sp
    mov a,#4*40                 ; "-"
    jmp mk_c
mk_sp:
    mov a,#CELL_SP
mk_c:
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov a,r1
    add a,#R_COL
    call poke_at
    mov a,r5
    jz mk_w
    mov a,#C_YELLOW<<1|C_YELLOW<<5
    jmp poke_b
mk_w:
    mov a,#C_WHITE<<1|C_CYAN<<5
    jmp poke_b
    PGEND 0C00h

; ===========================================================================
    org 0C00h
; name: who are they? Up to 8 letters or digits.
name:
    call clear
    mov r3,#1
    mov r1,#t_what&0FFh
    call say2
    mov r3,#6
    mov r1,#t_then&0FFh
    call say2
    mov r1,#SLOTS+4
    mov @r1,#S_LINE
    clr a
    xset TLEN
nm_draw:
    mov a,#S_LINE
    call poke_slot
    mov r0,#FN_W_REGDATA
    mov r4,#COLS
    mov r2,#4
    call nm_sp
    mov r1,#TYPED
    xget TLEN
    mov r2,a
    jz nm_end
nm_c:
    movx a,@r1
    call cellof
    mov r0,#FN_W_REGDATA
    movx @r0,a
    inc r1
    dec r4
    djnz r2,nm_c
nm_end:
    mov a,r4
    mov r2,a
    mov a,#4*40                 ; "-": the next one's place
    mov r0,#FN_W_REGDATA
    movx @r0,a
    dec r4
    mov a,r4
    mov r2,a
    call nm_sp
    mov a,#C_YELLOW<<1|C_YELLOW<<5
    movx @r0,a
    mov a,#4
    movx @r0,a
nm_l:
    call frame
    xget KEY
    jb7 nm_l
    mov r7,a
    xrl a,#KC_ENT
    jz nm_ent
    xrl a,#KC_ENT!KC_CLR
    jz nm_clr
    mov a,r7
    add a,#nkeys&0FFh
    movp a,@a
    jz nm_l
    mov r7,a
    xget TLEN
    mov r1,a
    xrl a,#NAME_LEN
    jz nm_l
    mov a,r1
    inc a
    movx @r0,a
    mov a,r1
    add a,#TYPED
    mov r1,a
    mov a,r7
    movx @r1,a
    jmp nm_draw
nm_clr:
    xget TLEN
    jz nm_l
    dec a
    movx @r0,a
    jmp nm_draw
nm_ent:
    xget TLEN
    jz nm_l
    mov r3,a                    ; r3 letters
    mov r2,#7
    mov a,#MYNAME
    call poke_at
    mov r0,#FN_W_REGDATA
    mov r1,#TYPED
    mov r4,#NAME_LEN
nm_s:
    mov a,r3
    jz nm_z
    dec r3
    movx a,@r1
    inc r1
nm_z:
    movx @r0,a
    djnz r4,nm_s
    clr a
    xset TLEN
    FARC PG_CTL,K_NAME
    jmp rooms
nm_sp:                          ; r2 spaces
    dec r4
    mov a,#CELL_SP
    movx @r0,a
    djnz r2,nm_sp
    ret
na_ask:
    ASK_ENT
    xget TRIES
    jz na_room
    jmp title
na_room:
    jmp leave
    charset
nkeys:  db "0123456789",0,0,0,0,"LP",0,"WERTUIOQSDFGHJKAZXCVBM",0,0,0,0,0,"YN",0,0
    PGEND 0D00h

; ===========================================================================
    org 0D00h
; say: the text r1 (its column, its colour, the letters), of page $E, on line
; r3; say2: ...of page $A. Clobbers A, r0-r5, F1.
say2:
    clr f1
    cpl f1
    jmp sy_go
say:
    clr f1
sy_go:
    mov a,r1
    mov r5,a
    mov a,r3
    add a,#S_TEXT
    call poke_slot
    mov r0,#FN_W_REGDATA
    mov r4,#COLS
    mov a,r5
    mov r1,a
    call t_get
    jz sy_c
    mov r2,a                    ; to its column
sy_s:
    mov a,#CELL_SP
    movx @r0,a
    dec r4
    djnz r2,sy_s
sy_c:
    inc r1
    mov a,r1
    call t_get
    mov r5,a
    inc r1
sy_l:
    mov a,r1
    call t_get
    jb1 sy_pad                  ; (0FFh)
    movx @r0,a
    inc r1
    djnz r4,sy_l
    jmp sy_col
sy_pad:
    mov a,#CELL_SP
sy_p:
    movx @r0,a
    djnz r4,sy_p
sy_col:
    mov a,r5
    movx @r0,a
    mov a,#4
    movx @r0,a
    mov a,r3                    ; and there it is
    add a,#SLOTS
    mov r1,a
    mov a,r3
    add a,#S_TEXT
    mov @r1,a
    ret

cellof:                         ; A = the cell of a capital or a digit
    add a,#100h-41h
    jc co_a
    add a,#41h-30h              ; a digit is 4 x itself
    rl a
    rl a
    ret
co_a:
    add a,#nalpha&0FFh
    movp a,@a
    ret
    include "charset.inc"
nalpha: db "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    charset

; clear: every line blank, no sprites; the top line's characters go one a
; frame: twelve of them. Clobbers A, r0-r5.
clear:
    mov r1,#CURSX
    mov @r1,#SPR_OFF
    mov r1,#MOREX
    mov @r1,#SPR_OFF
    mov r1,#SLOTS
    mov r2,#ROWS
cl_l:
    mov @r1,#S_BLANK
    inc r1
    djnz r2,cl_l
    mov r3,#11
cl_h:
    mov r4,#CELL_SP
    mov r5,#0
    call hd_send
cl_w:
    mov a,@r1                   ; (HREG: the vblank zeroes it)
    jnz cl_w
    mov a,r3
    dec r3
    jnz cl_h
    ret
    include "single.inc"

; my_id: two bytes of our own: from the clock, the counter and the count of
; transactions, and never 0, 0. Clobbers A, r0-r2.
my_id:
    mov r2,#7
    mov a,#MYID
    call poke_at
    mov a,#FN_R_ACKSEQ&0FFh
    call mb_get
    mov r2,a
    mov r1,#FRAMES
    mov a,t
    add a,r2
    xrl a,@r1
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov a,@r1
    orl a,#1
    movx @r0,a
    ret
    include "poke.inc"
    PGEND 0E00h

    org 0E00h
t_get:
    jf1 t_other
    movp a,@a
    ret
t_other:
    jmp t_get2
WHT equ C_WHITE<<1|C_WHITE<<5
YEL equ C_YELLOW<<1|C_YELLOW<<5
CYN equ C_CYAN<<1|C_CYAN<<5
    include "charset.inc"
t_fuji:  db 0,WHT,"F U J I A C R O",0FFh
t_game:  db 0,YEL,"THE ACRONYM GAME"
t_race:  db 4,YEL,"R A C E",0FFh
t_racc:  db 2,WHT,"RACCOONS ATE",0FFh
t_couch: db 1,WHT,"COUCH ENTIRELY",0FFh
t_ent:   db 3,CYN,"PRESS ENTER",0FFh
t_lost:  db 0,YEL,"CONNECTION LOST",0FFh
t_again: db 2,WHT,"TRYING AGAIN",0FFh
t_join:  db 4,YEL,"JOINING",0FFh
t_noans: db 1,YEL,"NO ANSWER FROM",0FFh
t_server: db 3,YEL,"THE SERVER",0FFh
t_says:  db 0,YEL,"THE SERVER SAYS:",0FFh
t_noroom: db 2,WHT,"NO SUCH ROOM",0FFh
t_ask:   db 1,YEL,"FINDING ROOMS",0FFh
t_rooms: db 3,YEL,"THE ROOMS",0FFh
t_pick:  db 0,CYN,"STICK AND ENTER",0FFh
    charset
    PGEND 0F00h

    PAGE_TAIL
