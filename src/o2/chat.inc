; chat.inc -- page 2: what comes from the server (the frame in FBUF), and the
; chat's window, by farcall (V_*).
;
; The server keeps the last 128 rows; we have the room of 27, so ours are a
; stretch of them, LO up to HI, round and round the slots 0-26 (SLOT0 is
; LO's). Five are on the screen, from TOP. Usually HI is NEXT, the next row
; to come. Looking back past LO asks the server for more (G), and those drop
; the newest; then HI is behind NEXT, live rows are only counted, and going
; down again asks for what is missing. Rows go by the low byte of their
; number: they are never more than 128 apart.
;
; When a vote begins the chat stays at the first entry (HOLD, FL_PARK) until
; the player has voted: five rows are too few for the entries and the talk.

ASKFOR  equ 60                  ; frames to wait for old rows

    PAGE_HEAD
    db e_reset&0FFh             ; V_RESET: a new link: no rows, no STATE
    db e_step&0FFh              ; V_STEP: a frame: scrolls and asks
    db e_apply&0FFh             ; V_APPLY: the frame in FBUF
    db e_bottom&0FFh            ; V_BOTTOM: to the newest row
    db e_look&0FFh              ; V_LOOK: the lines on the screen, again
e_reset:
    clr a
    xset NEXTL
    xset NEXTH
    xget FLG
    anl a,#FL_MUTE|FL_CUT
    orl a,#FL_DEAF|FL_PLOST|FL_FRESH
    movx @r0,a
    call cut
    jmp view
e_look:
    jmp view
e_apply:
    jmp apply
e_bottom:
    call bottom
    jmp view

e_step:
    xget REQT                   ; waiting for rows?
    jz vs_go
    dec a
    movx @r0,a
    jnz vs_go
    xset UPN                    ; they did not come: there are none
    xset DNN
vs_go:
    xget UPN
    jz vs_down
    call top_lo                 ; TOP - LO
    jz vs_ask
    jb7 vs_ask
    xget TOP
    dec a
    movx @r0,a
    xget UPN
    dec a
    movx @r0,a
    jmp view
vs_ask:
    xget REQT
    jnz vs_x
    mov a,#ASKFOR
    movx @r0,a
    xorb NFLAG,NF_UP
    ret
vs_down:
    call hi_end                 ; HI - (TOP + 5)
    mov r3,a
    xget DNN
    jz vs_blank
    call at_end
    jz vs_done
    mov a,r3
    jz vs_askd
    jb7 vs_askd
    xget DNN
    dec a
    movx @r0,a
    xinc TOP
    jmp view
vs_done:
    xset DNN
    ret
vs_blank:                       ; rows we should show and have not
    mov a,r3
    jb7 vs_miss
vs_x:
    ret
vs_miss:
    call hi_next
    jz vs_x
vs_askd:
    xget REQT
    jnz vs_x
    mov a,#ASKFOR
    movx @r0,a
    xorb NFLAG,NF_DOWN
    ret

; bottom: TOP to where the newest row is the last line.
bottom:
    xget NEXTL
    add a,#100h-CHATVIS
    xset TOP
    clr a
    xset UPN
    xset DNN
    xset REQT
    call hi_next
    jz bo_x
    xget TOP                    ; the rows we have are old ones: those five
    xset LO                     ; are asked for (e_step)
    xset HI
bo_x:
    ret

; cut: no rows; the next one is the first. The screen's lines are above it.
cut:
    xget NEXTL
    xset LO
    xset HI
    clr a
    xset SLOT0
    jmp bottom
    PGEND 900h

; ===========================================================================
    org 0900h
; The distances. A, r0, r1.
top_lo:                         ; TOP - LO
    xget LO
    cpl a
    inc a
    mov r1,a
    xget TOP
    add a,r1
    ret
hi_lo:                          ; HI - LO: rows kept
    xget LO
    cpl a
    inc a
    mov r1,a
    xget HI
    add a,r1
    ret
hi_next:                        ; 0: HI is NEXT
    xget NEXTL
    mov r1,a
    xget HI
    xrl a,r1
    ret
hi_end:                         ; HI - (TOP + 5)
    xget TOP
    add a,#CHATVIS
    cpl a
    inc a
    mov r1,a
    xget HI
    add a,r1
    ret
at_end:                         ; 0: the newest row is the last line
    xget NEXTL
    mov r1,a
    xget TOP
    add a,#CHATVIS
    xrl a,r1
    ret

; slot_of: A = the slot of the row A after LO (0-27). Clobbers r0, r1.
slot_of:
    mov r1,a
    xget SLOT0
    add a,r1
    add a,#100h-NCHAT
    jc so_x
    add a,#NCHAT
so_x:
    ret

; view: which slots the five lines show, and the arrow. Clobbers A, r0-r5.
view:
    call hi_lo
    mov r2,a
    call top_lo
    mov r3,a                    ; the first line's place after LO
    mov r1,#LNO                 ; the beam past the chat first: a line drawn
vw_w:                           ; from the old list and the next from the new
    mov a,@r1                   ; one is a row twice, or none, for a frame.
    orl a,#1                    ; (LNO 6 or 7: at 8 the vblank may be next,
    xrl a,#CHATVIS+2            ; which reads line 1's)
    jnz vw_w
    mov r4,#SLOTS+1
    mov r5,#CHATVIS
vw_l:
    mov a,r3
    cpl a
    add a,r2                    ; rows - place - 1: a carry if it is there
    mov a,#S_BLANK
    jnc vw_put
    mov a,r3
    call slot_of
vw_put:
    xch a,r4
    mov r1,a
    xch a,r4
    mov @r1,a
    inc r4
    inc r3
    djnz r5,vw_l
    call at_end
    mov r1,#MOREX
    mov @r1,#SPR_OFF
    jz vw_x
    mov @r1,#X0+8*(COLS-1)
vw_x:
    ret

; r_low: drop LO; r_high: drop the newest kept.
r_low:
    xinc LO
    mov a,#1
    call slot_of
    xset SLOT0
    ret
r_high:
    xget HI
    dec a
    movx @r0,a
    ret

; fget: A = byte A of the frame. Clobbers nothing else.
fget:
    add a,#FBUF&0FFh
    FCALL p4_get
    ret
    PGEND 0A00h

; ===========================================================================
    org 0A00h
; apply: the frame in FBUF, DN bytes, done with after. Clobbers A, r0-r7.
apply:
    clr a
    call fget
    mov r7,a
    xrl a,#CS_LINE
    jz ap_line
    xrl a,#CS_LINE!CS_PATCH
    jz ap_patch
    xrl a,#CS_PATCH!CS_COMMIT
    jz ap_commit
    xrl a,#CS_COMMIT!CS_ROOM
    jz ap_room
    xrl a,#CS_ROOM!CS_ERROR
    jnz ap_done
    mov a,#1
    call fget
    inc a
    xset NEVT
ap_done:
    mov r0,#DN
    mov @r0,#0
    mov r0,#FRDY
    mov @r0,#0
    ret
ap_line:                        ; (jumps: the stack is short)
    jmp line
ap_patch:
    call patch
    jmp ap_done
ap_room:
    jmp room
ap_commit:
    xtst FLG,FL_PLOST
    jnz ap_ack
    xoff FLG,FL_FRESH
    xorb FLG,FL_STATE
ap_ack:
    mov a,#1                    ; our action answered?
    call fget
    jz ap_done
    mov r1,a
    xget ASEQ
    xrl a,r1
    jnz ap_done
    xget ASTAT
    jz ap_done
    clr a
    movx @r0,a
    xget TXACT
    xrl a,#ACT_SAY
    jnz ap_done
    xset TXACT                  ; the line is said: another one
    xset TLEN
    xorb FLG,FL_LINE
    xoff FLG,FL_PARK            ; (what is answered is down there)
    call bottom
    call view
    jmp ap_done

; patch: the first of the STATE's bytes, into ours. Clobbers A, r0-r6.
patch:
    mov r3,#1                   ; r3 where we read
pt_run:
    mov r1,#DN
    mov a,r3
    cpl a
    add a,@r1
    jnc pt_x                    ; no more
    mov a,r3
    call fget
    mov r4,a                    ; r4 the offset
    mov a,r3
    add a,#2
    call fget
    mov r5,a                    ; r5 how many
    jz pt_x
    mov a,r3
    add a,#3
    mov r3,a
    mov a,r4
    jnz pt_part
    mov a,r5                    ; the STATE whole: good again
    add a,#100h-STNEED
    jnc pt_l
    xoff FLG,FL_PLOST
    jmp pt_l
pt_part:
    xtst FLG,FL_PLOST
    jnz pt_x
pt_l:
    mov a,r4
    add a,#100h-STNEED
    jc pt_x                     ; past all we need
    add a,#(STNEED+stmap)&0FFh
    movp a,@a
    jz pt_n
    mov r1,a
    mov a,r3
    call fget
    movx @r1,a
pt_n:
    inc r3
    inc r4
    djnz r5,pt_l
    jmp pt_run
pt_x:
    ret
stmap:
    db ST_PHASE,ST_TURN,ST_SEAT,0,0,ST_CLOCK,0,ST_NLET
    db ST_LET,ST_LET+1,ST_LET+2,ST_LET+3,ST_LET+4,ST_LET+5,ST_LET+6
    db 0,0,ST_MINE,ST_VOTE
STNEED  equ 19
    if (O_CLOCK<>5)||(O_NLET<>7)||(O_LETTERS<>8)||(O_MINE<>17)||(O_VOTE<>18)
    error "chat.inc: stmap"
    endif
    PGEND 0B00h

; ===========================================================================
    org 0B00h
; line: a row of chat; ends in ap_done, as ln_old and room do. Clobbers A, r0-r7.
line:
    mov a,#1+L_STYLE
    call fget
    jb6 ln_oldj
    jb7 ln_begin
    xtst FLG,FL_DEAF            ; (from before our HELLO, or R)
    jnz ln_x
    call num_next               ; r3, r4 its number - NEXT
    jnz ln_far
    mov a,r4
    jnz ln_farh
    jmp live
ln_far:
    mov a,r4
ln_farh:
    jb7 ln_x                    ; below: we have it
    xorb NFLAG,NF_LOST          ; above: rows are missing
ln_x:
    jmp ap_done
ln_oldj:
    jmp ln_old
ln_begin:                       ; the count begins again here
    xoff FLG,FL_DEAF
    call num_next
    orl a,r4
    jz live
    mov a,r4                    ; (below: two of our R's were answered)
    jb7 ln_x
    mov a,#1                    ; ...further on: the rest is gone
    call fget
    xset NEXTL
    mov a,#2
    call fget
    xset NEXTH
    xoff FLG,FL_PARK
    call cut
; live: the next row.
live:
    call is_one                 ; a vote's first entry?
    jz lv_no
    xget NEXTL
    xset HOLD
    call may_vote
    jz lv_no
    xorb FLG,FL_PARK
    call hi_next
    jz lv_b
    call cut
    jmp lv_no
lv_b:
    call bottom
lv_no:
    call at_end
    mov r7,a                    ; r7 = 0: at the bottom: it goes on
    call hi_next
    jnz lv_count                ; what we keep is far from here
    call hi_lo
    xrl a,#NCHAT
    jnz lv_room
    call top_lo                 ; full: the oldest goes, unless it is shown
    jz lv_count
    call r_low
lv_room:
    call hi_lo
    call slot_of
    call row_put
    xinc HI
lv_count:
    xinc NEXTL
    jnz lv_n
    xinc NEXTH
lv_n:
    mov a,r7
    jnz lv_park
    xtst FLG,FL_PARK
    jz lv_down
    xget HOLD
    mov r1,a
    xget TOP
    xrl a,r1
    jz lv_park
lv_down:
    xinc TOP
lv_park:
    call lv_after
    call view
    jmp ap_done
num_next:                       ; r3 r4 = its number - NEXT; A = r3
    mov a,#1
    call fget
    mov r3,a
    mov a,#2
    call fget
    mov r4,a
    xget NEXTL
    cpl a
    add a,#1                    ; (fget and this: the carry is ours from here)
    mov r1,a
    xget NEXTH
    cpl a
    addc a,#0
    xch a,r1
    add a,r3
    mov r3,a
    mov a,r1
    addc a,r4
    mov r4,a
    mov a,r3
    ret
; row_put: the frame's row into slot A.
row_put:
    call poke_slot
    jmp rp_go
    PGEND 0C00h

; ===========================================================================
    org 0C00h
rp_go:
    mov r1,#DN                  ; r2 its letters
    mov a,@r1
    add a,#100h-(1+LINE_HDR)
    mov r2,a
    mov r3,#1+LINE_HDR
    mov r4,#COLS
rp_l:
    mov a,r2
    jz rp_pad
    dec r2
    mov a,r3
    inc r3
    call fget
    add a,#100h-20h
    jnc rp_sp
    add a,#100h-40h             ; (small letters: none come)
    jc rp_sp
    add a,#(charmap+40h)&0FFh
    movp a,@a
    jmp rp_put
rp_pad:
rp_sp:
    mov a,#CELL_SP
rp_put:
    mov r0,#FN_W_REGDATA
    movx @r0,a
    djnz r4,rp_l
    mov a,#1+L_STYLE            ; the colours: the words'
    call fget
    anl a,#0Fh
    add a,#100h-N_STYLES
    jnc rp_sty
    clr a
    add a,#100h-N_STYLES
rp_sty:
    add a,#(sty_col+N_STYLES)&0FFh
    movp a,@a
    mov r3,a                    ; r3 (as the second one, <<5)
    mov a,#1+L_LEAD
    call fget
    jz rp_one
    mov r5,a
    mov a,#1+L_STYLE
    call fget
    anl a,#0Fh
    xrl a,#ST_ENTRY
    jz rp_nos                   ; (an entry's number is white)
    mov a,#1+L_SEAT             ; ...the name's: its seat's
    call fget
    add a,#100h-SEATS
    jc rp_nos
    add a,#(seat_col+SEATS)&0FFh
    movp a,@a
    jmp rp_two
rp_nos:
    mov a,#C_WHITE<<1
rp_two:
    orl a,r3
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov a,r5                    ; its pairs of letters
    inc a
    clr c
    rrc a
    movx @r0,a
    ret
rp_one:                         ; one colour
    mov a,r3
    swap a
    orl a,r3
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov a,#4
    movx @r0,a
    ret
sty_col:                        ; chat, system, note, deal, entry, win, result
    db C_WHITE<<5,C_CYAN<<5,C_GREEN<<5,C_YELLOW<<5,C_YELLOW<<5,C_WHITE<<5,C_WHITE<<5
seat_col:
    db C_CYAN<<1,C_VIOLET<<1,C_YELLOW<<1,C_GREEN<<1,C_RED<<1
    db C_CYAN<<1,C_VIOLET<<1,C_YELLOW<<1,C_GREEN<<1,C_RED<<1
    include "charmap.inc"
    PGEND 0D00h

; ===========================================================================
    org 0D00h
; ln_old: a row we asked for: it goes on at either end.
ln_old:
    mov a,#1
    call fget
    mov r7,a
    xget HI
    xrl a,r7
    jnz lo_up
    call hi_next                ; the row at HI
    jz lo_x
    call hi_lo
    xrl a,#NCHAT
    jnz lo_app
    call top_lo
    jz lo_x
    call r_low
lo_app:
    call hi_lo
    call slot_of
    call row_put
    xinc HI
    jmp lo_did
lo_up:
    xget LO                     ; the row before LO
    dec a
    xrl a,r7
    jnz lo_x
    call hi_lo
    xrl a,#NCHAT
    jnz lo_pre
    call hi_end                 ; full: the newest goes, unless it is shown
    dec a
    jb7 lo_x
    call r_high
lo_pre:
    xget LO
    dec a
    movx @r0,a
    xget SLOT0
    jnz lo_s
    mov a,#NCHAT
lo_s:
    dec a
    movx @r0,a
    call row_put
lo_did:
    clr a
    xset REQT
    call view
lo_x:
    jmp ap_done

; is_one: A not 0 if the row is an entry's, and starts with "1.".
is_one:
    mov a,#1+L_STYLE
    call fget
    anl a,#0Fh
    xrl a,#ST_ENTRY
    jnz io_no
    mov a,#1+LINE_HDR
    call fget
    xrl a,#31h
    jnz io_no
    mov a,#2+LINE_HDR
    call fget
    xrl a,#2Eh
    jnz io_no
    inc a
    ret
io_no:
    clr a
    ret

; may_vote: A not 0 if we sit here, and have not voted.
may_vote:
    xget ST_SEAT
    add a,#100h-SEATS
    jc io_no
    xget ST_VOTE
    jnz io_no
    inc a
    ret

; lv_after: what a live row does besides: a parked chat goes on when the
; vote it waits at is history; the sounds.
lv_after:
    mov a,#1+L_STYLE
    call fget
    anl a,#0Fh
    mov r3,a
    jz la_chat
    xrl a,#ST_NOTE
    jz la_note
    xrl a,#ST_NOTE!ST_DEAL
    jz la_over
    xrl a,#ST_DEAL!ST_WIN
    jz la_over
    xrl a,#ST_WIN!ST_RESULT
    jnz la_x
la_over:
    xtst FLG,FL_PARK
    jz la_x
    xoff FLG,FL_PARK
    jmp bottom
la_chat:
    mov a,#1+L_LEAD
    call fget
    jz la_x
    mov r3,#SND_TALK
    jmp la_cue
la_note:
    mov a,#1+LINE_HDR
    call fget
    xrl a,#20h
    jz la_x
    mov r3,#SND_NOTE
la_cue:
    xget SNDQ                   ; (one that plays goes first)
    jnz la_x
    mov a,r3
    movx @r0,a
la_x:
    ret
    PGEND 0E00h

; ===========================================================================
    org 0E00h
; room: one of the list: its line in slot S_TEXT + n, its id in S_ROOMS + n.
; Clobbers A, r0-r7.
room:
    mov a,#1
    call fget
    mov r7,a
    xget RGOT
    xrl a,r7
    jnz rm_x                    ; (they come in order)
    mov a,r7
    add a,#100h-MENUMAX
    jc rm_x
    mov a,#2
    call fget
    xset RCOUNT
    add a,#100h-(MENUMAX+1)
    jnc rm_n
    mov a,#MENUMAX
    movx @r0,a
rm_n:
    mov a,r7
    add a,#S_ROOMS
    call poke_slot
    mov r3,#3
    mov r4,#ROOM_LEN
    call rm_copy
    mov a,r7
    add a,#S_TEXT+1             ; (under the heading)
    call poke_slot
    mov r0,#FN_W_REGDATA
    mov a,#CELL_SP              ; (the pointer's place)
    movx @r0,a
    mov r4,#ROOM_NAME
rm_c:
    mov a,r3
    inc r3
    call fget
    call rm_cell
    movx @r0,a
    djnz r4,rm_c
    mov a,#CELL_SP
    movx @r0,a
    mov a,r3                    ; how many sit there: two figures
    call fget
    mov r5,a
    add a,#100h-10
    jnc rm_1
    mov r5,a
    mov a,#4*1
    jmp rm_2
rm_1:
    mov a,#CELL_SP
rm_2:
    movx @r0,a
    mov a,r5
    rl a
    rl a
    movx @r0,a
    mov a,#C_WHITE<<1|C_CYAN<<5
    movx @r0,a
    mov a,#7
    movx @r0,a
    xinc RGOT
rm_x:
    jmp ap_done
rm_copy:                        ; r4 bytes from r3 on, as they are
    mov a,r3
    inc r3
    call fget
    mov r0,#FN_W_REGDATA
    movx @r0,a
    djnz r4,rm_copy
    ret
rm_cell:                        ; a letter's cell; r0 = the POKE again
    add a,#100h-20h
    jnc rl_sp
    add a,#100h-40h
    jc rl_up
    add a,#(charmap2+40h)&0FFh
    movp a,@a
    jmp rl_x
rl_up:
    add a,#100h-20h             ; a small letter
    jc rl_sp
    add a,#(charmap2+40h)&0FFh
    movp a,@a
    jmp rl_x
rl_sp:
    mov a,#CELL_SP
rl_x:
    mov r0,#FN_W_REGDATA
    ret
ROOM_NAME equ 12
charmap2:
    include "charmap2.inc"
    include "poke.inc"
    PGEND 0F00h

    PAGE_TAIL
