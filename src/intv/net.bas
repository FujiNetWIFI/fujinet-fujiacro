' ===========================================================================
' net.bas -- the stream protocol (docs/PROTOCOL.md) over the link
' (nstrans.bas), as src/net.c. The STATE comes as patches to a staged copy,
' then a commit; the chat as rows, numbered, which go to play.bas as they
' come. We report what we took (credit), so the server never sends more
' than the mailbox holds.
' ===========================================================================

    CONST PING_EVERY = 150      ' quiet passes between keepalives (each is answered)
    CONST DEAD_AFTER = 480      ' passes without a frame: the link is gone (FujiNet does not say)
    CONST ASK_AGAIN  = 60       ' HELLO or an action unanswered: again
    CONST RESYNC_GAP = 30       ' passes between RESYNCs
    CONST QUIET_SAY  = 60       ' passes of silence before a quiet credit (and every 256 after)
    CONST DECODE_MOST = 160     ' bytes decoded a pass
    CONST CHAT_HIST  = 60       ' rows of earlier chat asked for on joining
    CONST NET_NONE   = 0
    CONST NET_STATE  = 1
    CONST NET_ERROR  = 2
    CONST NET_LOST   = 3

    DIM link, joined, seq, credited, resync_hold, resync_owed
    DIM room_n, room_have
    DIM net_err, net_heard, net_r
    DIM net_resyncs, net_resent ' (for the rigs: how often a frame was lost, an action sent again)
    DIM q_ping, q_ask
    DIM act_n, act_wait         ' the action at ACTB not acknowledged yet (act_n 0: none)
    DIM row_deaf                ' a HELLO or an R is out: rows are ignored till the count begins again
    DIM my_ida, my_idb          ' the two bytes that say it is us again
    DIM #quiet, #row_next
    DIM ns_n, ns_t              ' a frame's payload length and type (net_send)

' net_send: frame ns_t with the ns_n bytes at RAWB + 1 into TXQ.
net_send: PROCEDURE
    ns_n = USR SEND(ns_t, ns_n)
END

send_credit: PROCEDURE
    credited = taken
    POKE RAWB + 1, credited
    ns_t = SC_CREDIT : ns_n = 1 : GOSUB net_send
END

' net_resync: something was lost: the STATE whole, and the chat from the
' row we lack.
net_resync: PROCEDURE
    resync_owed = 1
    IF resync_hold <> 0 OR joined = 0 THEN RETURN
    credited = taken
    POKE RAWB + 1, credited
    POKE RAWB + 2, #row_next AND 255
    POKE RAWB + 3, (#row_next / 256) AND 255
    row_deaf = 1
    ns_t = SC_RESYNC : ns_n = 3 : GOSUB net_send
    net_resyncs = net_resyncs + 1
    resync_hold = RESYNC_GAP
    resync_owed = 0
END

' net_open: link = 1 if the server answered.
net_open: PROCEDURE
    IF link THEN RETURN
    joined = 0
    credited = 0
    resync_hold = 0 : resync_owed = 0
    #quiet = 0 : q_ping = 0 : q_ask = 0
    GOSUB nst_open
    link = 1 - nst_dead
END

' HELLO: version, flags, room, name, our two bytes, and our chat's shape.
hello_frame: PROCEDURE
    WHILE my_ida = 0                    ' made up once: a redial is known by it
        #id_seed = #id_seed + #jiffy + RAND
        my_ida = #id_seed / 256
        my_idb = #id_seed
    WEND
    CALL FILLW(RAWB + 1, HELLO_LEN, 0)
    POKE RAWB + 1, PROTO_VERSION
    #adr = SRVTBL : #wrd = RAWB + 1 + H_ROOM : cnt = ROOM_LEN : GOSUB hello_text
    #adr = MYNAME : #wrd = RAWB + 1 + H_NAME : cnt = NAME_LEN : GOSUB hello_text
    POKE RAWB + 1 + H_ID, my_ida
    POKE RAWB + 2 + H_ID, my_idb
    POKE RAWB + 1 + H_COLS, 20
    POKE RAWB + 1 + H_HIST, CHAT_HIST
    POKE RAWB + 1 + H_PLAT, PLAT_INTV
    ns_t = SC_HELLO : ns_n = HELLO_LEN : GOSUB net_send
END

hello_text: PROCEDURE
    idx = 0
    WHILE idx < cnt
        chr = rb(#adr + idx)
        IF chr = 0 THEN EXIT WHILE
        POKE #wrd + idx, chr
        idx = idx + 1
    WEND
END

net_hello: PROCEDURE
    joined = 1
    net_heard = 0 : net_err = 0
    #quiet = 0 : q_ping = 0 : q_ask = 0
    act_n = 0
    #row_next = 0
    row_deaf = 1
    CALL FILLW(STAGE, STATE_LEN, 0)
    CALL FILLW(ST, STATE_LEN, 0)
    GOSUB hello_frame
END

net_drop: PROCEDURE
    GOSUB nst_close
    link = 0 : joined = 0
END

' net_poll: a pass of the link. net_r = NET_NONE, NET_STATE (a commit came),
' NET_ERROR (net_err) or NET_LOST.
net_poll: PROCEDURE
    net_r = NET_NONE
    IF link = 0 THEN net_r = NET_LOST : RETURN
    GOSUB nst_step
    IF nst_dead THEN GOSUB net_drop : net_r = NET_LOST : RETURN
    IF resync_hold THEN
        resync_hold = resync_hold - 1
    ELSEIF resync_owed THEN
        GOSUB net_resync
    END IF
    dec_left = DECODE_MOST
    WHILE 1
        cnt = USR DECODE
        IF cnt = 0 THEN EXIT WHILE
        #quiet = 0 : q_ping = 0 : q_ask = 0
        IF cnt = 255 THEN
            GOSUB net_resync
        ELSE
            GOSUB net_frame
            IF net_r = NET_ERROR THEN RETURN
        END IF
    WEND
    IF ((taken - credited) AND 255) >= 48 THEN GOSUB send_credit
    #quiet = #quiet + 1
    ' Nothing for a second: say so. A byte lost on the way was counted by
    ' the server and never by us; told the link is quiet, the server takes
    ' our count for its own (or the window would stay that much smaller).
    IF (#quiet AND 255) = QUIET_SAY THEN
        credited = taken
        POKE RAWB + 1, credited
        POKE RAWB + 2, CREDIT_QUIET
        ns_t = SC_CREDIT : ns_n = 2 : GOSUB net_send
    END IF
    q_ping = q_ping + 1
    IF q_ping = PING_EVERY THEN
        q_ping = 0
        ns_t = SC_PING : ns_n = 0 : GOSUB net_send
    END IF
    q_ask = q_ask + 1
    IF q_ask = ASK_AGAIN THEN
        q_ask = 0
        IF joined <> 0 AND net_heard = 0 THEN GOSUB hello_frame
    END IF
    IF act_n THEN
        act_wait = act_wait + 1
        IF act_wait = ASK_AGAIN THEN    ' it, or its answer, was lost
            net_resent = net_resent + 1
            GOSUB act_send
        END IF
    END IF
    IF #quiet > DEAD_AFTER THEN GOSUB net_drop : net_r = NET_LOST
END

' net_frame: the frame in NBUF (cnt bytes: type, payload).
net_frame: PROCEDURE
    chr = rb(NBUF)
    IF chr = CS_PATCH THEN
        CALL PATCH(cnt)
    ELSEIF chr = CS_COMMIT THEN
        IF joined THEN
            CALL COPYB(STAGE, ST, STATE_LEN)
            net_heard = 1
            chr = rb(NBUF + 1)
            IF chr <> 0 AND act_n <> 0 AND chr = PEEK(ACTB) THEN act_n = 0
            net_r = NET_STATE
        END IF
    ELSEIF chr = CS_LINE THEN
        IF joined <> 0 AND cnt > 1 + LINE_HDR THEN GOSUB net_line
    ELSEIF chr = CS_ROOM THEN
        GOSUB net_room
    ELSEIF chr = CS_ERROR THEN
        net_err = rb(NBUF + 1)
        net_r = NET_ERROR
    END IF
END

' A row of chat: ours if it is the next.
net_line: PROCEDURE
    #val = rb(NBUF + 1) + rb(NBUF + 2) * 256
    #wrd = #val - #row_next             ' how far ahead (its top bit: behind)
    IF rb(NBUF + 1 + L_STYLE) AND LINE_RESTART THEN
        row_deaf = 0
        IF #wrd < 32768 THEN #row_next = #val : #wrd = 0    ' (what was between is gone for good)
    END IF
    IF row_deaf THEN RETURN
    IF #wrd >= 32768 THEN RETURN        ' (a row we have)
    IF #wrd THEN GOSUB net_resync : RETURN
    #row_next = #row_next + 1
    GOSUB play_row
END

' A room's record (CS_ROOM: index, count, record) into ROOMS.
net_room: PROCEDURE
    IF cnt < 3 THEN RETURN
    chr = rb(NBUF + 1)
    IF cnt >= 3 + ROOM_REC AND chr < MAX_ROOMS THEN
        CALL COPYB(NBUF + 3, ROOMS + chr * ROOM_REC, ROOM_REC)
        room_have = room_have OR tbit(chr)
    END IF
    room_n = rb(NBUF + 2)
    IF room_n > MAX_ROOMS THEN room_n = MAX_ROOMS
END

' net_rooms: the room list (waited for, asked again until it comes):
' room_n rooms, 0 if none or no answer.
    DIM #nrt
net_rooms: PROCEDURE
    GOSUB net_open
    IF link = 0 THEN room_n = 0 : RETURN
    room_n = NONE
    room_have = 0
    FOR #nrt = 0 TO 599
        IF (#nrt % ASK_AGAIN) = 0 THEN
            ns_t = SC_ROOMS : ns_n = 0 : GOSUB net_send
        END IF
        GOSUB tick
        GOSUB net_poll
        IF net_r = NET_LOST THEN room_n = 0 : RETURN
        IF room_n <> NONE THEN
            val = tbit(room_n) - 1
            IF (room_have AND val) = val THEN RETURN
        END IF
    NEXT #nrt
    room_n = 0
END

' net_act: act na_act with the na_n bytes put at ACTB + 2 by the caller,
' who has seen that the last was answered (act_n 0).
    DIM na_act, na_n
net_act: PROCEDURE
    seq = seq + 1
    IF seq = 0 THEN seq = 1
    POKE ACTB, seq
    POKE ACTB + 1, na_act
    act_n = na_n + 2
    GOSUB act_send
END

act_send: PROCEDURE
    act_wait = 0
    CALL COPYB(ACTB, RAWB + 1, act_n)
    ns_t = SC_ACT : ns_n = act_n : GOSUB net_send
END

' net_close: goodbye, sent before the link is closed.
net_close: PROCEDURE
    IF link THEN
        IF joined THEN
            ns_t = SC_BYE : ns_n = 0 : GOSUB net_send
            #nrt = 0
            WHILE txq_len <> 0 AND #nrt < 30
                WAIT
                #nrt = #nrt + 1
                GOSUB nst_step
            WEND
        END IF
        GOSUB net_drop
    END IF
END

tbit:
    DATA 1, 2, 4, 8, 16, 32, 64, 128, 256
