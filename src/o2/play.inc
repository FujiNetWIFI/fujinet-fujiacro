; play.inc -- page 4: the screen FujiAcro is played on: the letters and the
; clock on the top line, five rows of chat, the line typed on.
; server/internal/screen is the same screen in Go (16 x 7), and the rig holds
; this one to it (tools/o2rig).

LEAVE_FOR equ 120               ; frames CLR waits for its second press
LINEMAX equ 13                  ; letters of the line on the screen

    PAGE_HEAD
    db m_play&0FFh              ; M_PLAY: from the menus, with a STATE
m_play:
    mov r0,#SLOTS
    mov @r0,#S_BLANK
    mov r0,#SLOTS+ROWS-1
    mov @r0,#S_LINE
    xget ST_PHASE
    xset SH_PHASE
    mov r2,a
    xget ST_TURN
    xset SH_TURN
    clr a
    xset SH_CLOCK
    xset SNDQ                   ; (the chat so far is silent)
    xset PFX
    xset LEAVING
    mov a,r2                    ; a chat parked at a vote that is over, or
    add a,#100h-PH_RESULT       ; ours is in: on with the talk
    jc mp_un
    xget ST_VOTE
    jz mp_look
mp_un:
    call unpark
mp_look:
    FARC PG_CHAT,V_LOOK
    xorb FLG,FL_LINE|FL_STATE

ml_l:                           ; ---- a frame ----
    call frame
    xget NEVT
    jnz ml_evt
    FARC PG_CHAT,V_STEP
    xtst FLG,FL_STATE
    jz ml_n
    xoff FLG,FL_STATE
    call state
ml_n:
    call keys
    call stick
    xtst FLG,FL_LINE
    jz ml_c
    xoff FLG,FL_LINE
    call lit
    call line_draw
ml_c:
    call cursor
    call head
    jmp ml_l
ml_evt:
    mov r1,#CURSX
    mov @r1,#SPR_OFF
    mov r1,#MOREX
    mov @r1,#SPR_OFF
    xget NEVT
    dec a
    jnz ml_err
    GOTO PG_MENU,U_LOST
ml_err:
    GOTO PG_MENU,U_ERROR

; state: a new STATE: the sounds of what changed, a parked chat let go.
; Clobbers A, r0-r7.
state:
    xorb FLG,FL_LINE
    xget ST_PHASE
    mov r2,a
    xget SH_TURN
    mov r3,a
    xget ST_TURN
    xrl a,r3
    jz se_clock
    xget ST_TURN
    xset SH_TURN
    mov a,r2
    jz se_note
    add a,#SND_DEAL-PH_WRITE
    jmp se_cue
se_note:
    mov a,#SND_NOTE
    jmp se_cue
se_clock:
    xget SH_CLOCK
    mov r3,a
    xget ST_CLOCK
    jz se_park
    mov r4,a
    xrl a,r3
    jz se_park
    mov a,r4
    add a,#100h-11
    jc se_park
    mov a,r2                    ; writing, or voting
    dec a
    jz se_tick
    dec a
    jnz se_park
se_tick:
    mov a,#SND_CLOCK
se_cue:
    xset SNDQ
se_park:
    xget ST_CLOCK
    xset SH_CLOCK
    xget SH_PHASE
    mov r3,a
    mov a,r2
    movx @r0,a
    xrl a,#PH_VOTE
    jz se_vote
    mov a,r3
    xrl a,#PH_VOTE
    jnz se_x
    jmp unpark
se_vote:
    xget ST_VOTE
    jz se_x
    jmp unpark
se_x:
    ret

    PGEND 0900h

; ===========================================================================
    org 0900h
    include "frame.inc"
    PGEND 0A00h

; ===========================================================================
    org 0A00h
; keys: KEY, into the line, or what it does. Clobbers A, r0-r7.
keys:
    xget ASTAT                  ; a line on its way: one key waits
    jz ky_free
    xget TXACT
    xrl a,#ACT_SAY
    jnz ky_free
    xget KEY
    jb7 ky_x
    orl a,#80h
    xset LEAVING
ky_x:
    ret
ky_free:
    xget LEAVING
    jb7 ky_late
    jz ky_go
    dec a
    movx @r0,a
    jnz ky_go
    call redraw
ky_go:
    xget KEY
    jb7 ky_held
    jmp ky_do
ky_held:                        ; CLR held takes back more and more
    xget JOYEV
    jb7 ky_rep
    ret
ky_rep:
    xget KEY
    xrl a,#K_HELD+KC_CLR
    jnz ky_x
    xget TLEN
    jz ky_x
    jmp ky_del
ky_late:
    anl a,#7Fh
    mov r7,a
    clr a
    movx @r0,a
    mov a,r7
ky_do:
    mov r7,a                    ; r7 the key
    xrl a,#KC_X
    jz ky_x_key
    mov a,r7
    xrl a,#KC_CLR
    jz ky_clr
    clr a
    xset LEAVING
    mov a,r7
    xrl a,#KC_ENT
    jz ky_ent
    jmp type
ky_x_key:                       ; the multiply key: twice is a star
    xget PFX
    jnz ky_type
    inc a
    movx @r0,a
    ret
ky_type:
    jmp type
ky_clr:
    xget PFX                    ; x CLR: all of it
    jz ky_c1
    clr a
    movx @r0,a
    xset TLEN
    jmp redraw
ky_c1:
    xget TLEN
    jz ky_leave
ky_del:
    dec a
    movx @r0,a
    jmp redraw
ky_leave:
    xget LEAVING
    jnz ky_out
    mov a,#LEAVE_FOR
    movx @r0,a
redraw:
    xorb FLG,FL_LINE
    ret
ky_out:
    mov r1,#CURSX
    mov @r1,#SPR_OFF
    mov r1,#MOREX
    mov @r1,#SPR_OFF
    GOTO PG_MENU,U_LEAVE
ky_ent:
    xset PFX
    xget TLEN
    jz ky_bare
    mov r2,#ACT_SAY
    xget ASTAT
    jz act
    mov a,#80h|KC_ENT           ; (once the scores asked for are here)
    xset LEAVING
    ret
ky_bare:                        ; nothing typed: begin, or the list again
    call redraw
    xget ST_PHASE
    mov r2,#ACT_START
    jz act
    xrl a,#PH_OVER
    jz act
    xrl a,#PH_OVER!PH_VOTE
    jnz ky_x2
    mov r2,#ACT_LIST
; act: send action r2, if none is on its way. Clobbers A, r0.
act:
    xget ASTAT
    jnz ky_x2
    mov a,r2
    xset TXACT
    xinc ASEQ
    jnz ac_n
    inc a
    movx @r0,a
ac_n:
    mov a,#1
    xset ASTAT
ky_x2:
    ret
    PGEND 0B00h

; ===========================================================================
    org 0B00h
; type: the key r7 onto the line. Clobbers A, r0-r7.
type:
    mov a,r7
    add a,#keymap&0FFh
    movp a,@a
    mov r3,a                    ; r3 its letter
    xget PFX
    jz ty_one
    clr a
    movx @r0,a
    mov r1,#marks&0FFh          ; after the multiply key: another mark
ty_m:
    mov a,r1
    movp a,@a
    jz ty_x
    xrl a,r3
    jz ty_mark
    inc r1
    inc r1
    jmp ty_m
ty_mark:
    inc r1
    mov a,r1
    movp a,@a
    mov r3,a
ty_one:
    mov a,r3
    jz ty_x
    xget TLEN
    mov r4,a
    jnz ty_room
    xget ST_TURN                ; its first letter: the turn it is for
    xset TXTURN
    mov a,r3
    xrl a,#20h
    jz ty_x                     ; (no space in front)
    jmp ty_cap
ty_room:
    add a,#100h-TYPEMAX
    jc ty_full
    mov a,r4                    ; a phrase's words have capitals
    add a,#TYPED-1
    mov r0,a
    movx a,@r0
    xrl a,#20h
    jnz ty_put
    xget ST_PHASE
    xrl a,#PH_WRITE
    jnz ty_put
    xget TYPED
    xrl a,#2Eh
    jz ty_put
ty_cap:
    mov a,r3
    add a,#100h-61h
    jnc ty_put
    mov a,r3
    add a,#100h-20h
    mov r3,a
ty_put:
    mov a,r4
    add a,#TYPED
    mov r0,a
    mov a,r3
    movx @r0,a
    xinc TLEN
ty_x:
    xorb FLG,FL_LINE
    ret
ty_full:
    mov a,#SND_TICK
    xset SNDQ
    ret
    charset
keymap:                         ; (the BIOS's codes)
    db "0123456789",0,0," ?lp+wertuioqsdfghjkazxcvbm.-*/=yn",0,0
marks:
    db ".,-'?!=:+&/",22h,"**l(p)s;",0
    include "poke.inc"
    PGEND 0C00h

; ===========================================================================
    org 0C00h
; line_draw: the line: what is typed, its end; or a hint. Clobbers A, r0-r7.
line_draw:
    mov a,#S_LINE
    call poke_slot
    mov r0,#FN_W_REGDATA
    mov a,#4*10                 ; ":"
    movx @r0,a
    mov r4,#COLS-1
    xget LEAVING
    jb7 ld_typed
    mov r1,#h_leave&0FFh
    jnz ld_hint
ld_typed:
    xget TLEN
    jnz ld_text
    xget ST_PHASE
    mov r1,#h_start&0FFh
    jz ld_hint
    xrl a,#PH_WRITE
    mov r1,#h_phrase&0FFh
    jz ld_hint
    xrl a,#PH_WRITE!PH_VOTE
    mov r1,#h_vote&0FFh
    jz ld_hint
    xrl a,#PH_VOTE!PH_OVER
    mov r1,#h_start&0FFh
    jz ld_hint
    mov r1,#h_chat&0FFh
ld_hint:
    mov r0,#FN_W_REGDATA
ld_h:
    mov a,r1
    movp a,@a
    jb1 ld_hend                 ; (0FFh)
    movx @r0,a
    inc r1
    djnz r4,ld_h
ld_hend:
    mov r5,#C_BLUE<<1|C_BLUE<<5
    jmp ld_pad
ld_text:
    mov r5,a                    ; from which letter on
    add a,#100h-LINEMAX
    jc ld_tail
    clr a
ld_tail:
    add a,#TYPED
    mov r1,a
    mov a,r5
    add a,#TYPED
    mov r5,a
ld_l:
    movx a,@r1
    inc r1
    add a,#100h-60h
    jnc ld_up
    add a,#100h-20h             ; a small letter
ld_up:
    add a,#(charmap+40h)&0FFh
    movp a,@a
    mov r0,#FN_W_REGDATA
    movx @r0,a
    dec r4
    mov a,r1
    xrl a,r5
    jnz ld_l
    mov r5,#C_WHITE<<1|C_WHITE<<5
ld_pad:
    mov r0,#FN_W_REGDATA
    mov a,r4
    jz ld_col
    mov a,#CELL_SP
ld_p:
    movx @r0,a
    djnz r4,ld_p
ld_col:
    mov a,r5
    movx @r0,a
    mov a,#4
    movx @r0,a
    ret
    include "charset.inc"
h_phrase: db "YOUR PHRASE",0FFh
h_vote:  db "VOTE OR CHAT",0FFh
h_start: db "ENTER=NEW GAME",0FFh
h_chat:  db "CHAT",0FFh
h_leave: db "AGAIN TO LEAVE",0FFh
    charset
    include "charmap.inc"
    PGEND 0D00h

; ===========================================================================
    org 0D00h
; lit: LIT = how many of the letters the words typed answer. Clobbers A,
; r0-r5.
lit:
    mov r3,#0                   ; r3 so many
    xget ST_PHASE
    xrl a,#PH_WRITE
    jnz li_x
    xget TLEN
    mov r2,a                    ; r2 letters to go
    jnz li_typed
    xget ST_MINE                ; ours is in: all
    jz li_x
    xget ST_NLET
    mov r3,a
    jmp li_x
li_typed:
    xget TYPED
    xrl a,#2Eh
    jz li_x
    mov r1,#TYPED
    mov r4,#1                   ; r4 1: a word's first letter is to come
li_l:
    movx a,@r1
    inc r1
    xrl a,#20h
    jz li_space
    xrl a,#20h
    mov r5,a
    mov a,r4
    jz li_n
    mov a,r5                    ; a letter?
    anl a,#0DFh
    mov r5,a
    add a,#100h-41h
    jnc li_n
    add a,#100h-26
    jc li_n
    mov r4,#0
    xget ST_NLET
    xrl a,r3
    jz li_x
    mov a,r3
    add a,#ST_LET
    mov r0,a
    movx a,@r0
    xrl a,r5
    jnz li_x
    inc r3
    jmp li_n
li_space:
    mov r4,#1
li_n:
    djnz r2,li_l
li_x:
    mov r1,#LIT
    mov a,r3
    mov @r1,a
    ret

; cursor: where the next letter goes; it blinks, and is yellow after the
; multiply key. None while a line is on its way. Clobbers A, r0-r2.
cursor:
    mov r2,#SPR_OFF
    xget ASTAT
    jz cu_on
    xget TXACT
    xrl a,#ACT_SAY
    jz cu_put
cu_on:
    mov r1,#FRAMES
    mov a,@r1
    jb4 cu_put
    xget TLEN
    add a,#100h-LINEMAX
    jnc cu_x
    clr a
cu_x:
    add a,#LINEMAX+1
    rl a
    rl a
    rl a
    add a,#X0
    mov r2,a
cu_put:
    mov r1,#CURSX
    mov a,r2
    mov @r1,a
    inc r1
    xget PFX
    mov @r1,#C_WHITE<<3
    jz cu_done
    mov @r1,#C_YELLOW<<3
cu_done:
    ret

; unpark: the vote is in, or over: the chat goes on. Clobbers A, r0-r7.
unpark:
    xtst FLG,FL_PARK
    jz un_x
    xoff FLG,FL_PARK
    FARC PG_CHAT,V_BOTTOM
un_x:
    ret
; stick: up and down look back through the chat, left and right ask for the
; scores, the button turns the sound off and on. Clobbers A, r0-r7.
stick:
    xget JOYEV
    jz sk_x
    mov r5,a
    jb0 sk_up
    jb1 sk_down
    jb4 sk_mute
    anl a,#J_LEFT|J_RIGHT
    jz sk_x
    mov r2,#ACT_SCORE
    jmp act
sk_up:
    clr a
    xset DNN
    mov r0,#UPN
    jmp sk_by
sk_down:
    clr a
    xset UPN
    mov r0,#DNN
sk_by:
    movx a,@r0
    add a,#100h-3
    jc sk_x
    add a,#3+2
    movx @r0,a
sk_x:
    ret
sk_mute:
    xget FLG
    xrl a,#FL_MUTE
    movx @r0,a
    mov a,#SND_TICK
    xset SNDQ
    ret
    PGEND 0E00h

; ===========================================================================
    org 0E00h
; head: one character of the top line a frame: 0-7 the letters, 8-11 the
; clock. Clobbers A, r0-r5.
head:
    mov r1,#HREG
    mov a,@r1
    jnz hd_x
    xinc HK
    add a,#100h-12
    jnc hd_k
    clr a
    movx @r0,a
hd_k:
    movx a,@r0
    mov r3,a                    ; r3 which, r4 its cell, r5 its colour<<1
    mov r5,#C_WHITE<<1
    add a,#100h-8
    jc hd_clock
    xget ST_NLET
    jz hd_name
    mov r2,a
    mov a,r3
    cpl a
    add a,r2                    ; NLET - r3 - 1
    mov r4,#CELL_SP
    jnc hd_put                  ; past the last
    mov r5,#C_YELLOW<<1
    mov r1,#LIT
    mov a,r3
    cpl a
    add a,@r1
    jnc hd_let
    mov r5,#C_GREEN<<1
hd_let:
    mov a,r3
    add a,#ST_LET
    mov r0,a
    movx a,@r0
    add a,#(alpha-41h)&0FFh
    jmp hd_get
hd_name:
    mov a,r3
    add a,#h_name&0FFh
hd_get:
    movp a,@a
    mov r4,a
hd_put:
    call hd_send
hd_x:
    ret
hd_clock:
    mov r2,a                    ; r2 0: minutes, 1: ":", 2: tens, 3: ones
    mov r4,#CELL_SP
    xget ST_CLOCK
    jz hd_put
    mov r1,a
    add a,#100h-11
    jc hd_min
    mov r5,#C_RED<<1
hd_min:
    mov r4,#0
hd_m:
    mov a,r1                    ; r4 the minutes, r1 what is left
    add a,#100h-60
    jnc hd_sec
    mov r1,a
    inc r4
    jmp hd_m
hd_sec:
    mov a,r2
    jz hd_dig
    mov r4,#10                  ; ":"
    dec a
    jz hd_dig
    dec a
    mov r2,a
    mov r4,#0
hd_t:
    mov a,r1
    add a,#100h-10
    jnc hd_ones
    mov r1,a
    inc r4
    jmp hd_t
hd_ones:
    mov a,r2
    jz hd_dig
    mov a,r1
    mov r4,a
hd_dig:
    mov a,r4
    rl a
    rl a
    mov r4,a
    jmp hd_put
    include "charset.inc"
h_name: db "FUJIACRO"
alpha:  db "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    charset
    include "single.inc"
    PGEND 0F00h

    PAGE_TAIL
