' ===========================================================================
' play.bas -- the screen FujiAcro is played on, as src/play.c: the letters
' and the clock, the scores, the chat, a line to type on, the keypad's
' strip. server/internal/screen is the same screen in Go, and the rig
' holds this one to it (tools/intvsim, check).
'
' The chat is kept as the display words that show it (CHATB, CHAT_KEEP rows
' round and round). Rows are counted from the start (#row_n so far, eight
' blank ones first); the screen shows eight from #row_top on. When a vote
' begins, the chat stays at the first entry (#row_hold) until the player
' has voted: eight rows are too few for the entries and the talk.
'
' What a pass finds changed is drawn at the next pass's start, in the
' frame's blank.
' ===========================================================================

    CONST LEAVE_FOR = 180       ' passes CLEAR waits for its second press
    CONST PAGE_ROWS = 4

    CONST D_HEAD  = 1           ' to draw: the letters and the clock,
    CONST D_SCORE = 2           ' the scores,
    CONST D_CHAT  = 4           ' the chat,
    CONST D_LINE  = 8           ' the line,
    CONST D_FOOT  = 16          ' the strip under it

    DIM playing, draws, parked, sending, leaving
    DIM typed_turn, shown_turn, shown_phase, shown_clock, shown_lit
    DIM auto_num, mode_kept     ' a vote put the keypad in digits; the mode to go back to
    DIM scr_rep                 ' passes the disc has been held
    DIM sty, lead, lng, seat
    DIM #row_n, #row_top, #row_hold

    ' the colors: a seat's name, a style's words
seat_col:
    DATA C_TAN, C_YELLOW, C_GREEN, C_RED, C_TAN, C_TAN, C_YELLOW, C_GREEN, C_RED, C_TAN
sty_col:
    DATA C_WHITE, C_TAN, C_GREEN, C_YELLOW, C_YELLOW, C_WHITE, C_WHITE

play_reset: PROCEDURE
    playing = 0 : draws = 0 : parked = 0
    sending = 0 : leaving = 0 : auto_num = 0
    #row_n = CHAT_ROWS : #row_top = 0
    CALL FILLW(CHATB, CHAT_KEEP * 20, 0)
    ed_name = 0 : ed_max = SAY_LEN : ed_mode = MODE_T9 : ed_over = 0
    GOSUB ed_reset
END

' ---- the chat ------------------------------------------------------------------------

' play_row: the row of chat in NBUF (cnt bytes, its type first).
play_row: PROCEDURE
    lng = cnt - 1 - LINE_HDR
    IF lng > 20 THEN lng = 20
    sty = rb(NBUF + 1 + L_STYLE) AND 127
    IF sty >= N_STYLES THEN sty = ST_CHAT
    seat = rb(NBUF + 1 + L_SEAT)
    lead = rb(NBUF + 1 + L_LEAD)
    IF lead > lng THEN lead = lng
    #adr = USR SLOT(#row_n)
    CALL FILLW(#adr, 20, 0)
    #clr = C_WHITE
    IF seat < SEATS AND sty <> ST_ENTRY THEN #clr = seat_col(seat)
    CALL TXT_PUT(NBUF + 1 + LINE_HDR, #adr, lead, #clr)
    CALL TXT_PUT(NBUF + 1 + LINE_HDR + lead, #adr + lead, lng - lead, sty_col(sty))
    val = 0                                     ' at the bottom: it goes on
    IF #row_top + CHAT_ROWS = #row_n THEN val = 1
    IF sty = ST_ENTRY AND lead = 2 AND rb(NBUF + 1 + LINE_HDR) = 49 THEN
        #row_hold = #row_n
        IF PEEK(ST + O_VOTE) = 0 AND PEEK(ST + O_SEAT) < SEATS THEN
            IF val = 0 THEN #row_top = #row_n - CHAT_ROWS : val = 1
            parked = 1
        END IF
    END IF
    #row_n = #row_n + 1
    IF val THEN
        IF parked = 0 OR #row_top < #row_hold THEN #row_top = #row_top + 1
    END IF
    IF parked THEN                              ' (what came after that vote: it is history)
        IF sty = ST_DEAL OR sty = ST_RESULT OR sty = ST_WIN THEN parked = 0 : #row_top = #row_n - CHAT_ROWS
    END IF
    IF #row_n - #row_top > CHAT_KEEP THEN #row_top = #row_n - CHAT_KEEP
    draws = draws OR D_CHAT
    IF playing = 0 THEN RETURN
    IF lead <> 0 AND sty = ST_CHAT THEN
        sid = SND_TALK : GOSUB snd_cue
    ELSEIF sty = ST_NOTE AND rb(NBUF + 1 + LINE_HDR) <> 32 THEN
        sid = SND_NOTE : GOSUB snd_cue
    END IF
END

chat_draw: PROCEDURE
    CALL CHAT_SHOW(#row_top)
    IF #row_top + CHAT_ROWS < #row_n THEN #BACKTAB(CHAT_TOP * 20 + CHAT_ROWS * 20 - 1) = 11 * 8 + C_WHITE   ' + : more below
END

chat_bottom: PROCEDURE
    #row_top = #row_n - CHAT_ROWS
    draws = draws OR D_CHAT
END

' look: half a page up (val) or down.
look: PROCEDURE
    IF val THEN
        #val = 0                                ' the oldest row there is
        IF #row_n > CHAT_KEEP THEN #val = #row_n - CHAT_KEEP
        IF #row_n < CHAT_ROWS * 2 THEN #val = #row_n - CHAT_ROWS ELSE IF #val < CHAT_ROWS THEN #val = CHAT_ROWS
        IF #row_top <= #val THEN RETURN
        IF #row_top < #val + PAGE_ROWS THEN #row_top = #val ELSE #row_top = #row_top - PAGE_ROWS
    ELSE
        IF #row_top + CHAT_ROWS >= #row_n THEN RETURN
        #row_top = #row_top + PAGE_ROWS
        IF #row_top + CHAT_ROWS > #row_n THEN #row_top = #row_n - CHAT_ROWS
    END IF
    draws = draws OR D_CHAT
END

' ---- the top ---------------------------------------------------------------------------

' lit: val = how many of the letters are answered.
lit: PROCEDURE
    val = 0
    IF PEEK(ST + O_PHASE) <> PH_WRITE THEN RETURN
    IF ed_n = 0 THEN
        IF PEEK(ST + O_MINE) THEN val = PEEK(ST + O_NLET)
        RETURN
    END IF
    IF PEEK(TYPED) <> 46 THEN val = USR MATCHED(ed_n)
END

head_draw: PROCEDURE
    GOSUB hud_new
    GOSUB lit
    shown_lit = val
    cnt = PEEK(ST + O_NLET)
    IF cnt > MAX_ACRO THEN cnt = MAX_ACRO
    IF cnt THEN
        #clr = C_GREEN
        FOR idx = 0 TO cnt - 1
            IF idx = val THEN #clr = C_YELLOW
            POKE HUDB + idx, (PEEK(ST + O_LETTERS + idx) - 32) * 8 + #clr
        NEXT idx
        hud = 8
    ELSE
        #adr = VARPTR txt_name(0) : cnt = 8 : #clr = C_WHITE : GOSUB hud_text
        hud = 10
    END IF
    val = PEEK(ST + O_PHASE)
    IF val > PH_OVER THEN val = PH_OVER
    #adr = VARPTR txt_phase(val * 8) : cnt = 7 : #clr = C_WHITE : GOSUB hud_text
    val = PEEK(ST + O_CLOCK)
    IF val THEN
        #clr = C_WHITE
        IF val <= 10 THEN #clr = C_RED
        tmp = 0
        WHILE val >= 60
            val = val - 60 : tmp = tmp + 1
        WEND
        POKE HUDB + 16, (16 + tmp) * 8 + #clr
        POKE HUDB + 17, 26 * 8 + #clr           ' :
        tmp = 0
        WHILE val >= 10
            val = val - 10 : tmp = tmp + 1
        WEND
        POKE HUDB + 18, (16 + tmp) * 8 + #clr
        POKE HUDB + 19, (16 + val) * 8 + #clr
    END IF
    CALL ROW_PUT(0)
END

txt_name:
    DATA 70, 117, 106, 105, 65, 99, 114, 111
txt_phase:
    DATA 87, 97, 105, 116, 105, 110, 103, 0     ' Waiting
    DATA 87, 114, 105, 116, 101, 0, 0, 0        ' Write
    DATA 86, 111, 116, 101, 0, 0, 0, 0          ' Vote
    DATA 82, 101, 115, 117, 108, 116, 115, 0    ' Results
    DATA 79, 118, 101, 114, 0, 0, 0, 0          ' Over

' score_len: len = how long seat `seat`'s name and score are ("KATE 12").
score_len: PROCEDURE
    #adr = ST + O_SEATS + seat * SEAT_REC
    lng = 0
    WHILE lng < NAME_LEN
        IF PEEK(#adr + lng) = 0 THEN EXIT WHILE
        lng = lng + 1
    WEND
    lng = lng + 2
    IF PEEK(#adr + S_SCORE) >= 10 THEN lng = lng + 1
    IF PEEK(#adr + S_SCORE) >= 100 THEN lng = lng + 1
END

score_put: PROCEDURE
    cnt = NAME_LEN
    IF hud > 0 THEN hud = hud + 2
    #adr = ST + O_SEATS + seat * SEAT_REC
    #clr = seat_col(seat) : GOSUB hud_text
    hud = hud + 1
    #num = PEEK(ST + O_SEATS + seat * SEAT_REC + S_SCORE)
    #clr = C_WHITE : GOSUB hud_num
END

' score_draw: the scores, the best first, as many as fit; always ours.
    DIM taken_n, mine_len, seen
score_draw: PROCEDURE
    taken_n = 0
    FOR idx = 0 TO SEATS - 1
        #adr = ST + O_SEATS + idx * SEAT_REC
        IF PEEK(#adr + S_FLAGS) AND SF_USED THEN
            tmp = PEEK(#adr + S_SCORE)
            jdx = taken_n
            WHILE jdx > 0
                kdx = PEEK(BYSC + jdx - 1)
                IF PEEK(ST + O_SEATS + kdx * SEAT_REC + S_SCORE) >= tmp THEN EXIT WHILE
                POKE BYSC + jdx, kdx
                jdx = jdx - 1
            WEND
            POKE BYSC + jdx, idx
            taken_n = taken_n + 1
        END IF
    NEXT idx
    mine_len = 0
    seat = PEEK(ST + O_SEAT)
    IF seat < SEATS THEN GOSUB score_len : mine_len = lng
    seen = 0
    GOSUB hud_new
    idx = 0
    WHILE idx < taken_n
        seat = PEEK(BYSC + idx)
        GOSUB score_len
        tmp = hud
        IF hud > 0 THEN tmp = hud + 2
        IF tmp + lng > 20 THEN EXIT WHILE
        IF seat = PEEK(ST + O_SEAT) THEN
            seen = 1
        ELSEIF mine_len <> 0 AND seen = 0 THEN
            IF tmp + lng + 2 + mine_len > 20 THEN       ' the last place there is: ours
                seat = PEEK(ST + O_SEAT)
                GOSUB score_put
                EXIT WHILE
            END IF
        END IF
        GOSUB score_put
        idx = idx + 1
    WEND
    CALL ROW_PUT(1)
    CALL COPYB(ST + O_SEATS, SEATSH, SEATS * SEAT_REC)
    POKE SEATSH + SEATS * SEAT_REC, PEEK(ST + O_SEAT)
END

' ---- the bottom ---------------------------------------------------------------------------

line_draw: PROCEDURE
    IF ed_n <> 0 AND leaving = 0 THEN
        GOSUB ed_line
    ELSE
        GOSUB hud_new
        POKE HUDB, 30 * 8 + C_WHITE             ' >
        hud = 1 : cnt = 19 : #clr = C_TAN
        val = PEEK(ST + O_PHASE)
        IF leaving THEN
            IF kb_on <> 0 AND ed_pad = 0 THEN #adr = VARPTR txt_escl(0) ELSE #adr = VARPTR txt_leave(0)
        ELSEIF val = PH_WRITE THEN
            #adr = VARPTR txt_phrase(0)
        ELSEIF val = PH_VOTE THEN
            #adr = VARPTR txt_vote(0)
        ELSE
            #adr = VARPTR txt_chat(0)
        END IF
        GOSUB hud_text
    END IF
    CALL ROW_PUT(INPUT_ROW)
END

foot_draw: PROCEDURE
    GOSUB ed_strip
    IF t9_n = 0 THEN
        cnt = 20 : #clr = C_TAN
        val = PEEK(ST + O_PHASE)
        IF ed_n THEN
            IF hud THEN #adr = VARPTR txt_space(0) : GOSUB hud_text
        ELSEIF val = PH_WAIT OR val = PH_OVER THEN
            #adr = VARPTR txt_start(0) : GOSUB hud_text
        ELSEIF val = PH_VOTE THEN
            #adr = VARPTR txt_list(0) : GOSUB hud_text
        ELSEIF hud THEN
            #adr = VARPTR txt_mode(0) : GOSUB hud_text
        END IF
    END IF
    CALL ROW_PUT(FOOT_ROW)
END

    ' (in ASCII, 0 ended)
txt_phrase:
    ASM DECLE "YOUR PHRASE", 0
txt_vote:
    ASM DECLE "VOTE OR CHAT", 0
txt_chat:
    ASM DECLE "CHAT", 0
txt_leave:
    ASM DECLE "CLEAR again: leave", 0
txt_escl:
    ASM DECLE "ESC again: leave", 0
txt_start:
    ASM DECLE "ENTER: new game", 0
txt_list:
    ASM DECLE "ENTER: see all", 0
txt_mode:
    ASM DECLE "button: abc 123", 0
txt_space:
    ASM DECLE "0:space ENTER:ok", 0

' play_draw: what the last pass changed.
play_draw: PROCEDURE
    IF playing = 0 THEN RETURN
    IF draws AND D_CHAT THEN GOSUB chat_draw
    IF draws AND D_LINE THEN GOSUB line_draw
    IF draws AND D_HEAD THEN GOSUB head_draw
    IF draws AND D_FOOT THEN GOSUB foot_draw
    IF draws AND D_SCORE THEN GOSUB score_draw
    draws = 0
END

' ---- the game ------------------------------------------------------------------------------

play_enter: PROCEDURE
    GOSUB scr_begin
    shown_turn = PEEK(ST + O_TURN)
    shown_phase = PEEK(ST + O_PHASE)
    shown_clock = 0
    playing = 1
    IF parked THEN
        IF shown_phase > PH_VOTE OR PEEK(ST + O_VOTE) <> 0 THEN parked = 0 : GOSUB chat_bottom
    END IF
    draws = D_HEAD + D_SCORE + D_CHAT + D_LINE + D_FOOT
    GOSUB vote_mode
END

' vote_mode: with nothing typed and a vote to give, the keypad types digits;
' else what it did before.
vote_mode: PROCEDURE
    IF ed_n THEN RETURN
    val = 0
    IF PEEK(ST + O_PHASE) = PH_VOTE AND PEEK(ST + O_VOTE) = 0 AND PEEK(ST + O_SEAT) < SEATS AND ed_over = 0 THEN val = 1
    IF val = auto_num THEN RETURN
    auto_num = val
    IF val THEN
        mode_kept = ed_mode
        ed_mode = MODE_NUM
    ELSEIF ed_over = 0 THEN
        ed_mode = mode_kept
    END IF
    draws = draws OR D_FOOT
END

play_state: PROCEDURE
    draws = draws OR D_HEAD
    IF USR SAME(ST + O_SEATS, SEATSH, SEATS * SEAT_REC) = 0 OR PEEK(SEATSH + SEATS * SEAT_REC) <> PEEK(ST + O_SEAT) THEN draws = draws OR D_SCORE
    val = PEEK(ST + O_CLOCK)
    tmp = PEEK(ST + O_PHASE)
    IF shown_turn <> PEEK(ST + O_TURN) THEN
        shown_turn = PEEK(ST + O_TURN)
        ed_over = 0
        sid = SND_NOTE
        IF tmp >= PH_WRITE AND tmp <= PH_OVER THEN sid = SND_DEAL + tmp - PH_WRITE
        GOSUB snd_cue
        draws = draws OR D_LINE OR D_FOOT
    ELSEIF val <> shown_clock AND val <> 0 AND val <= 10 AND (tmp = PH_WRITE OR tmp = PH_VOTE) THEN
        sid = SND_CLOCK : GOSUB snd_cue
    END IF
    shown_clock = val
    IF parked THEN                      ' the vote is in, or over: on with the talk
        IF (tmp = PH_VOTE AND PEEK(ST + O_VOTE) <> 0) OR (tmp <> PH_VOTE AND shown_phase = PH_VOTE) THEN parked = 0 : GOSUB chat_bottom
    END IF
    shown_phase = tmp
    GOSUB vote_mode
END

' play_pass: the player's part of a pass. pr_ret = 1: leave.
play_pass: PROCEDURE
    pr_ret = 0
    IF leaving THEN
        leaving = leaving - 1
        IF leaving = 0 THEN draws = draws OR D_LINE
    END IF
    tmp = ed_n
    GOSUB ed_pass
    IF ed_ev = ED_ESC THEN
        IF leaving THEN pr_ret = 1 : RETURN
        leaving = LEAVE_FOR
        draws = draws OR D_LINE
    ELSEIF leaving <> 0 AND (ev_key <> KEY_NONE OR ed_ev <> ED_NONE) THEN
        leaving = 0
        draws = draws OR D_LINE
    END IF
    IF ed_ev = ED_CHANGE THEN
        IF tmp = 0 THEN typed_turn = PEEK(ST + O_TURN)
        draws = draws OR D_LINE OR D_FOOT
    ELSEIF ed_ev = ED_BAD THEN
        sid = SND_TICK : GOSUB snd_cue
        draws = draws OR D_LINE OR D_FOOT
    ELSEIF ed_ev = ED_ENTER THEN
        val = PEEK(ST + O_PHASE)
        IF ed_n THEN
            sending = ACT_SAY
        ELSEIF val = PH_WAIT OR val = PH_OVER THEN
            sending = ACT_START
        ELSEIF val = PH_VOTE THEN
            sending = ACT_LIST
        END IF
        kq_hold = sending
        draws = draws OR D_LINE OR D_FOOT
    END IF
    IF sending <> 0 AND act_n = 0 THEN
        na_act = sending : na_n = 0
        IF sending = ACT_SAY THEN
            POKE ACTB + 2, typed_turn
            CALL COPYB(TYPED, ACTB + 3, ed_n)
            na_n = ed_n + 1
        END IF
        GOSUB net_act
        sending = 0 : kq_hold = 0
        GOSUB ed_reset
        GOSUB vote_mode
        IF parked = 0 THEN GOSUB chat_bottom
        draws = draws OR D_LINE OR D_FOOT
    END IF
    ' the disc looks back through the chat, again and again while it is held
    IF inp_dir AND (IN_UP + IN_DOWN) THEN
        IF t9_n = 0 THEN scr_rep = scr_rep + 1
    ELSE
        scr_rep = 0
    END IF
    IF scr_rep >= 30 THEN scr_rep = 20 : ev_dir = inp_dir
    IF ev_dir AND IN_UP THEN
        val = 1 : GOSUB look
    ELSEIF ev_dir AND IN_DOWN THEN
        val = 0 : GOSUB look
    END IF
    IF draws AND D_LINE THEN
        GOSUB lit
        IF val <> shown_lit THEN draws = draws OR D_HEAD
    END IF
END
