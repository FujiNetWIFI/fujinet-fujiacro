; net.inc -- page 1: the link, by farcall (N_*): one step a frame that never
; waits (docs/PROTOCOL.md).
;
; The FujiNet's TCP socket is driven one transaction at a time, each posted
; in one frame and seen answered in a later one: a WRITE of a frame that is
; due, else a STATUS now and then (is the socket still up), else a READ (with
; nothing waiting its answer is a NAK). Every answer replaces the cart's
; reply buffer, so a READ's bytes are decoded, some a frame, before anything
; else is posted. (FujiBarrage's.)
;
; A frame's first bytes go into FBUF; once its sums are right FRDY says so,
; and nothing more is decoded until chat.inc has used it. A frame whose sums
; are wrong is lost: we ask for what we lack (R).

HALFSEC     equ 30              ; frames
PING_AFTER  equ 10              ; half seconds without a frame: P;
DEAD_AFTER  equ 30              ; ...the link is gone
ACT_AGAIN   equ 90              ; frames an action waits for its answer
QUIET_AFTER equ 60              ; frames of silence: a quiet credit
TELL_BYTES  equ 48              ; bytes taken: a credit
NTIMEOUT    equ 240             ; frames a transaction may be out
RD_MAX      equ 192             ; the most a READ asks for (the window: 208)
DCHUNK      equ 24              ; bytes decoded a frame
OLDROWS     equ 8               ; rows a G asks for
HISTORY     equ 20              ; ...and HELLO

    PAGE_HEAD
    db e_step&0FFh              ; N_STEP
    db e_init&0FFh              ; N_INIT: the socket has just opened
e_step:
    jmp n_step
e_init:                         ; NLINK to AAGE, DLEFT to FRDY: 0
    mov r0,#NLINK
    mov r2,#AAGE+1-NLINK
    clr a
ni_l:
    movx @r0,a
    inc r0
    djnz r2,ni_l
    mov r0,#DLEFT
    mov r2,#FRDY+1-DLEFT
ni_d:
    mov @r0,a
    inc r0
    djnz r2,ni_d
    mov a,#NL_UP
    xset NLINK
    ret

n_step:
    xget NLINK
    jz ns_lost
    call ns_txn                 ; the transaction out
    xget NEVT
    jnz ns_x
    mov r1,#FRDY                ; its bytes
    mov a,@r1
    jnz ns_none
    mov r1,#DLEFT
    mov a,@r1
    jz ns_none
    call decode
ns_none:
    jmp ns_clock                ; the clocks, then the next one
ns_x:
    ret
ns_lost:
    clr a
    xset NLINK
    inc a
    xset NEVT
    ret

; ns_clock: what falls due. Clobbers A, r0-r2.
ns_clock:
    xget ASTAT                  ; an action sent, and not answered
    xrl a,#2
    jnz nc_t
    xinc AAGE
    xrl a,#ACT_AGAIN
    jnz nc_t
    mov a,#1
    xset ASTAT
nc_t:
    xinc NTOLD
    xrl a,#QUIET_AFTER
    jnz nc_h
    movx @r0,a
    xorb NFLAG,NF_CRED
nc_h:
    xget NSTAT
    anl a,#7Fh
    jz nc_half
    movx a,@r0
    dec a
    movx @r0,a
    jmp nc_x
nc_half:
    mov a,#80h|HALFSEC
    movx @r0,a
    xinc NQUIET
    xrl a,#DEAD_AFTER
    jz ns_lost
    xrl a,#DEAD_AFTER!PING_AFTER
    jz nc_ping
    xrl a,#PING_AFTER!(PING_AFTER*2)
    jnz nc_x
nc_ping:
    xorb NFLAG,NF_PING
    xtst FLG,FL_PLOST           ; an R that did nothing: again
    jz nc_x
    xorb NFLAG,NF_LOST
nc_x:
    jmp ns_post
    PGEND 900h

; ===========================================================================
    org 0900h
; ns_txn: the transaction out: answered? Its answer taken. Clobbers A, r0-r7.
ns_txn:
    xget NKIND
    jz nt_x
    xinc NWAIT
    xrl a,#NTIMEOUT
    jnz nt_chk
    jmp ns_lost
nt_chk:
    call fn_done
    jnz nt_x                    ; still out
    xget NKIND
    mov r7,a
    clr a
    movx @r0,a
    call fn_ack
    jnz nt_x                    ; a NAK: nothing (a READ with none waiting)
    mov a,r7
    xrl a,#NK_READ
    jnz nt_nrd
    mov a,#FN_R_RXLEN_LO&0FFh
    call mb_get
    jz nt_x
    mov r2,a
    mov r1,#DLEFT
    mov @r1,a
    inc r1                      ; (DPOS)
    mov @r1,#0
    xget TAKEN                  ; taken
    add a,r2
    movx @r0,a
    clr a
    xset NTOLD
    xget NOWED
    add a,r2
    movx @r0,a
    add a,#100h-TELL_BYTES
    jnc nt_x
    xorb NFLAG,NF_CRED
    ret
nt_nrd:
    mov a,r7
    xrl a,#NK_STATUS
    jnz nt_x
    mov a,#(FN_R_DATA+2)&0FFh   ; STATUS: connected?
    call mb_get
    jnz nt_x
    mov a,#FN_R_DATA&0FFh       ; ... or bytes still waiting
    call mb_get
    jnz nt_x
    mov a,#(FN_R_DATA+1)&0FFh
    call mb_get
    jnz nt_x
    jmp ns_lost
nt_x:
    ret

; ns_post: the next transaction, once nothing is out and the last READ is
; decoded. Clobbers A, r0-r7, F1.
ns_post:
    xget NKIND
    jnz np_x
    mov r1,#DLEFT
    mov a,@r1
    jnz np_x
    xget NFLAG                  ; a frame due?
    jnz np_flag
np_act:
    xget ASTAT
    dec a
    jnz np_nw
    mov a,#2
    movx @r0,a
    clr a
    xset AAGE
    jmp action
np_flag:
    jmp due
np_nw:
    xget NSTAT
    jb7 np_st
    mov r3,#NC_READ
    mov r4,#2
    call net_begin
    mov r6,#RD_MAX
    mov r5,#0
    call fn_par2                ; the length, then a 0
    clr a
    call fn_par1
    mov r7,#NK_READ
post_go:                        ; post it: r7 its kind
    call fn_post
    mov a,r7
    xset NKIND
    clr a
    xset NWAIT
np_x:
    ret
np_st:
    anl a,#7Fh
    movx @r0,a
    mov r3,#NC_STATUS           ; STATUS: two parameters, 0
    mov r4,#2
    call net_begin
    clr a
    call fn_par1
    clr a
    call fn_par1
    mov r7,#NK_STATUS
    jmp post_go
    PGEND 0A00h

; ===========================================================================
    org 0A00h
; decode: up to DCHUNK of the reply's bytes, or to a frame's end. Clobbers A,
; r0-r7. r2 bytes left, r3 where the next one is, r4 the COBS block's to
; come, r5, r6 the sums, r7 the byte.
decode:
    mov r2,#FBUF>>8             ; POKE at the frame's next byte
    mov r0,#DN
    mov a,@r0
    add a,#FBUF&0FFh
    call poke_at
    mov r0,#DLEFT
    mov a,@r0
    mov r2,a
    inc r0
    mov a,@r0
    mov r3,a
    inc r0
    mov a,@r0
    mov r4,a
    mov r0,#DS1
    mov a,@r0
    mov r5,a
    inc r0
    mov a,@r0
    mov r6,a
    mov r0,#DCNT
    mov @r0,#DCHUNK
dc_l:
    mov a,r2
    jz dc_out
    dec r2
    mov a,r3
    inc r3
    add a,#FN_R_DATA&0FFh
    call mb_get
    jz dc_end                   ; 0: a frame's end
    mov r7,a
    mov a,r4
    jz dc_code
    dec r4
    call d_byte
dc_n:
    mov r0,#DCNT
    mov a,@r0
    dec a
    mov @r0,a
    jnz dc_l
dc_out:
    mov r0,#DLEFT
    mov a,r2
    mov @r0,a
    inc r0
    mov a,r3
    mov @r0,a
    inc r0
    mov a,r4
    mov @r0,a
    mov r0,#DS1
    mov a,r5
    mov @r0,a
    inc r0
    mov a,r6
    mov @r0,a
    ret
dc_code:                        ; a block's code: the zero before it, unless
    mov a,r7                    ; it is the frame's first or comes after 255
    mov r4,a
    mov r0,#DFIRST
    mov a,@r0
    jz dk_1
    mov r7,#0
    call d_byte
dk_1:
    mov r0,#DFIRST
    mov @r0,#1
    dec r4
    mov a,r4
    xrl a,#254
    jnz dc_n
    mov @r0,#0
    jmp dc_n
dc_end:
    call fr_end
    mov r5,#0
    mov r6,#0
    mov r4,#0
    mov r0,#DFIRST
    mov @r0,#0
    mov r0,#FRDY                ; a frame: chat.inc's turn, which zeroes DN
    mov a,@r0
    jnz dc_out
    mov r0,#DN
    mov @r0,#0
    mov a,r2                    ; (kept over it)
    mov r7,a
    mov r2,#FBUF>>8
    mov a,#FBUF&0FFh
    call poke_at
    mov a,r7
    mov r2,a
    jmp dc_n
    if (DPOS<>DLEFT+1)||(DBLK<>DPOS+1)||(DN<>DFIRST+1)||(DS2<>DS1+1)
    error "net.inc: ram.inc's order has changed"
    endif
    include "poke.inc"
    PGEND 0B00h

; ===========================================================================
    org 0B00h
; d_byte: the frame's next byte, r7. Clobbers A, r0, r1.
d_byte:
    mov a,r7                    ; s1 += b, s2 += s1
    mov r1,a
    mov a,r5
    call add255
    mov r5,a
    mov r1,a
    mov a,r6
    call add255
    mov r6,a
    mov r0,#DL2                 ; the last two
    mov a,r7
    xch a,@r0
    dec r0
    mov @r0,a
    mov r0,#DN
    mov a,@r0
    inc @r0
    jb7 db_long
    add a,#100h-FBLEN
    jc db_x
    mov r0,#FN_W_REGDATA
    mov a,r7
    movx @r0,a
db_x:
    ret
db_long:                        ; (no frame is: it never ends well)
    mov @r0,a
    ret

; add255: A + r1, mod 255 (256 is 1, 255 is 0).
add255:
    add a,r1
    jnc ad_n
    inc a
ad_n:
    inc a
    jz ad_x
    dec a
ad_x:
    ret

; fr_end: a frame has ended. The sums ran over the two sent as well, a and b:
; they are right if s1 = 2a + b and s2 = 2(2a + b). (After a: 2a, s2 + 2a;
; after b: 2a + b, and with s2 = b: b + 2a + 2a + b.) Clobbers A, r0, r1, r7.
fr_end:
    mov r0,#DN
    mov a,@r0
    jz fe_x                     ; (two zeros in a row)
    add a,#100h-3
    jnc fe_bad
    mov r0,#DL1
    mov a,@r0
    mov r1,a
    call add255
    mov r1,a
    inc r0
    mov a,@r0
    call add255
    mov r1,a
    xrl a,r5
    jnz fe_bad
    mov a,r1
    call add255
    xrl a,r6
    jnz fe_bad
    clr a                       ; good: the server lives
    xset NQUIET
    xorb NLINK,NL_HEARD
    mov r0,#DN                  ; (without its sums)
    mov a,@r0
    add a,#100h-2
    mov @r0,a
    mov r0,#FRDY
    inc @r0
fe_x:
    ret
fe_bad:                         ; something was lost
    xorb NFLAG,NF_LOST
    ret


; action: the action in TXB, or a line said. Both end in send.
action:
    mov a,#SC_ACT
    xset TXB
    xget ASEQ
    xset TXB+1
    mov r2,#3
    xget TXACT
    xrl a,#ACT_SAY
    jnz ac_go
    xget TLEN
    add a,#4
    mov r2,a
ac_go:
    mov r4,#TXB
    clr f1
    jmp send
    if (DL2<>DL1+1)
    error "net.inc: DL1, DL2"
    endif
    PGEND 0C00h

; ===========================================================================
    org 0C00h
; due: the first of the frames NFLAG (A) has. One that is not a HELLO or a
; list of rooms waits until there is a server. Clobbers A, r0-r7, F1.
due:
    mov r5,a
    jb0 du_hello
    jb1 du_rooms
    jb7 du_bye
    jb2 du_lost
    jb6 du_cred
    jb3 du_up
    jb4 du_down
    jmp du_ping
du_hello:
    mov a,#(~NF_HELLO)&0FFh
    call du_off
    mov r2,#HELLO_LEN+1
    clr f1
    cpl f1
    mov r4,#0
    jmp send
du_rooms:
    mov a,#(~NF_ROOMS)&0FFh
    call du_off
    mov a,#SC_ROOMS
    jmp du_one
du_bye:
    mov a,#(~NF_BYE)&0FFh
    call du_off
    mov a,#SC_BYE
    jmp du_one
du_ping:
    mov a,#(~NF_PING)&0FFh
    call du_off
    mov a,#SC_PING
du_one:
    mov r2,#1
    jmp du_send
du_lost:                        ; R: taken, and the next row we lack
    mov a,#(~(NF_LOST|NF_CRED))&0FFh
    call du_off
    xorb FLG,FL_DEAF|FL_PLOST
    call du_took
    xget NEXTL
    xset SB+2
    xget NEXTH
    xset SB+3
    mov a,#SC_RESYNC
    mov r2,#4
    jmp du_send
du_cred:                        ; C: taken; quiet, if nothing came since
    mov a,#(~NF_CRED)&0FFh
    call du_off
    xget NOWED
    mov r6,a
    call du_took
    mov a,#CREDIT_QUIET
    xset SB+2
    mov a,#SC_CREDIT
    mov r2,#3
    mov r5,a
    mov a,r6
    jz du_c1
    dec r2
du_c1:
    mov a,r5
    jmp du_send
du_up:                          ; G: from LO - 1 up
    mov a,#(~NF_UP)&0FFh
    call du_off
    xget LO
    dec a
    mov r3,a
    mov a,#1
    jmp du_g
du_down:                        ; ...from HI on
    mov a,#(~NF_DOWN)&0FFh
    call du_off
    xget HI
    mov r3,a
    clr a
du_g:
    xset SB+4
    mov a,#OLDROWS
    xset SB+3
    mov a,r3
    xset SB+1
    cpl a                       ; its high byte: NEXT's, or one less
    inc a
    mov r4,a
    jz du_g0                    ; (r3 = 0: never past NEXTL)
    xget NEXTL
    add a,r4                    ; NEXTL - r3: no carry, a borrow
    xget NEXTH
    jc du_gh
    dec a
    jmp du_gh
du_g0:
    xget NEXTH
du_gh:
    xset SB+2
    mov a,#SC_ROWS
    mov r2,#5
du_send:                        ; the r2 bytes at SB, the first of them A
    xset SB
    mov r4,#SB
    clr f1
    jmp send
du_took:                        ; SB+1 = taken: nothing owed
    xget TAKEN
    xset SB+1
    clr a
    xset NOWED
    xset NTOLD
    ret
du_off:                         ; NFLAG = r5 & A
    anl a,r5
    xset NFLAG
    ret
    PGEND 0D00h

; ===========================================================================
    org 0D00h
; send: a frame of r2 bytes, r4 the first one's place (F1: HELLO, which is
; made as it goes): their sums after them, a WRITE of it all as COBS and a 0.
; Clobbers A, r0-r7.
send:
    mov a,r2
    mov r7,a                    ; r7 bytes, r1 which
    mov r3,#0
    mov r5,#0
    mov r1,#0
sd_s:
    call tx_at
    mov r6,a
    mov a,r1
    xch a,r6
    mov r1,a
    mov a,r3
    call add255
    mov r3,a
    mov r1,a
    mov a,r5
    call add255
    mov r5,a
    mov a,r6
    mov r1,a
    inc r1
    mov a,r1
    xrl a,r7
    jnz sd_s
    mov a,r3
    xset SUMS
    mov a,r5
    xset SUMS+1
    mov a,r7
    xset TMP0                   ; (fn_begin wants r7)
    mov r3,#NC_WRITE
    mov r5,#0
    mov a,r4
    mov r1,a
    mov r4,#1
    call net_begin
    mov a,r1
    mov r4,a
    xget TMP0
    mov r7,a
    add a,#4                    ; the sums, a code, the 0
    mov r6,a
    call fn_par2
    mov a,r7
    add a,#2
    mov r3,a                    ; r3 bytes left
    mov r1,#0                   ; COBS: each run up to a zero: its length + 1,
sd_run:                         ; then it. r1 where, r5 its start
    mov a,r1
    mov r5,a
    mov r6,#1
sd_scan:
    mov a,r3
    jz sd_emit
    dec r3
    call tx_at
    inc r1
    jz sd_zero
    inc r6
    jmp sd_scan
sd_zero:
    call sd_out
    mov a,r3                    ; (a zero at the end: one more empty run)
    jnz sd_run
    mov a,#1
    call fn_tx
    jmp sd_end
sd_emit:
    call sd_out
sd_end:
    clr a
    call fn_tx
    mov r7,#NK_WRITE
    jmp post_go
sd_out:                         ; r6, then its r6-1 bytes from r5
    mov a,r6
    call fn_tx
so_l:
    dec r6
    mov a,r6
    jz so_x
    mov a,r1
    xch a,r5
    mov r1,a
    call tx_at
    call fn_tx
    inc r1
    mov a,r1
    xch a,r5
    mov r1,a
    jmp so_l
so_x:
    ret

; tx_at: A = byte r1 of the frame of r7 (F1: HELLO), sums and all.
; Clobbers r0, r2.
tx_at:
    mov a,r7                    ; r1 - r7
    cpl a
    inc a
    add a,r1
    jc ta_sum
    jf1 ta_hello
    mov a,r4
    add a,r1
    mov r0,a
    movx a,@r0
    ret
ta_sum:
    add a,#SUMS
    mov r0,a
    movx a,@r0
    ret
ta_hello:
    mov a,r1                    ; type, version, flags
    add a,#100h-(H_ROOM+1)
    jnc ta_first
    mov r2,a
    add a,#100h-(H_COLS-H_ROOM)
    jc ta_last
    mov a,r2                    ; the room, the name, our two bytes
    add a,#MISCAT
    mov r2,a
    FCALL g7
    ret
ta_first:
    mov a,r1
    jmp ta_t
ta_last:                        ; columns, history, capitals, platform
    add a,#H_ROOM+1
ta_t:
    add a,#hello_t&0FFh
    movp a,@a
    ret
hello_t:
    db SC_HELLO,PROTO_VERSION,0
    db COLS,HISTORY,CAP_UPPER|CAP_FEW,PLAT_ODYSSEY2
    if (H_NAME<>H_ROOM+ROOM_LEN)||(H_ID<>H_NAME+NAME_LEN)||(H_COLS<>H_ID+2)||(H_PLAT<>H_COLS+3)
    error "net.inc: HELLO"
    endif
    PGEND 0E00h

; ===========================================================================
    org 0E00h
; net_begin: the network device's command r3, r4 parameters. Clobbers A, r0,
; r2, r6, r7.
net_begin:
    mov r2,#NET_DEVICEID
    jmp fn_begin

; fn_par2: a two-byte parameter, r6 (low) r5 (high). Clobbers A, r0.
fn_par2:
    mov a,#2
    call fn_tx
    mov a,r6
    call fn_tx
    mov a,r5
    jmp fn_tx

    include "mail.inc"
    PGEND 0F00h

    PAGE_TAIL
