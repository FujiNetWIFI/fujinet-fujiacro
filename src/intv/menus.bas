' ===========================================================================
' menus.bas -- the title, the name and the rooms, as src/menus.c.
' ===========================================================================

title: PROCEDURE
    GOSUB scr_begin
    ' blue down to row 3, black, a green bar, black
    POKE BTAB + 20, 0
    POKE BTAB + 80, ADVANCE
    POKE BTAB + 100, ADVANCE
    POKE BTAB + 120, ADVANCE
    PRINT AT 22 COLOR C_WHITE, "F U J I A C R O"
    PRINT AT 42 COLOR C_YELLOW, "the acronym game"
    PRINT AT 106 COLOR C_YELLOW, "R A C E"
    PRINT AT 124 COLOR C_WHITE, "Raccoons Ate"
    PRINT AT 143 COLOR C_WHITE, "Couch Entirely"
    PRINT AT 184 COLOR C_WHITE, "Press ENTER"
    PRINT AT 221 COLOR C_TAN, "right button: sound"
    DO
        GOSUB tick
        IF (ev_btn AND (BTN_TOP + BTN_LEFT)) <> 0 OR ev_key <> KEY_NONE THEN EXIT DO
    LOOP WHILE 1
    sid = SND_DEAL : GOSUB snd_cue
END

name_entry: PROCEDURE
    GOSUB scr_begin
    PRINT AT 41 COLOR C_YELLOW, "What do they call"
    PRINT AT 68 COLOR C_YELLOW, "you?"
    IF kb_on THEN
        PRINT AT 141 COLOR C_TAN, "Up to 8 letters or"
        PRINT AT 161 COLOR C_TAN, "digits, then RTN"
    ELSE
        PRINT AT 141 COLOR C_TAN, "2 is A, 22 is B,"
        PRINT AT 161 COLOR C_TAN, "222 is C, and so on"
        PRINT AT 201 COLOR C_TAN, "CLEAR takes it back"
        PRINT AT 221 COLOR C_TAN, "ENTER when done"
    END IF
    GOSUB ed_reset
    ed_name = 1 : ed_max = NAME_LEN : ed_mode = MODE_ABC
    ed_ev = ED_CHANGE
    DO
        IF ed_ev THEN
            GOSUB ed_line
            CALL ROW_PUT(5)
        END IF
        GOSUB tick
        GOSUB ed_pass
    LOOP WHILE ed_ev <> ED_ENTER OR ed_n = 0
    CALL COPYB(TYPED, MYNAME, ed_n)
    POKE MYNAME + ed_n, 0
END

' room_list: the server's rooms: pick one. val = 1: SRVTBL is it; 0: none, or CLEAR.
    DIM rl_cur, rl_new, rl_row
room_list: PROCEDURE
    GOSUB scr_begin
    PRINT AT 80 COLOR C_YELLOW, "Asking for the rooms"
    #adr = SRVHOST : row = 6 : #clr = C_WHITE : GOSUB ccentre
    GOSUB net_rooms
    IF room_n = 0 THEN GOSUB msg_host : val = 0 : RETURN
    GOSUB scr_begin
    PRINT AT 0 COLOR C_WHITE, "FujiAcro: the rooms"
    PRINT AT 221 COLOR C_TAN, "Disc, then ENTER"
    rl_cur = 0 : rl_new = 0
    GOSUB rooms_draw
    DO
        GOSUB tick
        GOSUB net_poll
        IF net_r = NET_LOST OR ev_key = K_CLEAR OR ev_key = KEY_ESC THEN val = 0 : RETURN
        IF (ev_btn AND (BTN_TOP + BTN_LEFT)) <> 0 OR ev_key = K_ENTER OR ev_key = KEY_RETURN THEN EXIT DO
        IF (ev_dir AND IN_UP) <> 0 AND rl_cur > 0 THEN rl_new = rl_cur - 1
        IF (ev_dir AND IN_DOWN) <> 0 AND rl_cur + 1 < room_n THEN rl_new = rl_cur + 1
        IF rl_new <> rl_cur THEN
            rl_cur = rl_new
            GOSUB rooms_draw
            sid = SND_TICK : GOSUB snd_cue
        END IF
    LOOP WHILE 1
    CALL COPYB(ROOMS + rl_cur * ROOM_REC, SRVTBL, ROOM_LEN)
    POKE SRVTBL + ROOM_LEN, 0
    val = 1
END

' a room a row: its name, how many are there of how many; and under them
' what goes on in the one picked.
rooms_draw: PROCEDURE
    FOR rl_row = 0 TO room_n - 1
        GOSUB hud_new
        #wrd = ROOMS + rl_row * ROOM_REC
        #clr = C_TAN
        IF rl_row = rl_cur THEN #clr = C_YELLOW : POKE HUDB, 30 * 8 + C_YELLOW
        #adr = #wrd + 8 : hud = 1 : cnt = 12 : GOSUB hud_text
        hud = 14
        #num = PEEK(ROOMS + rl_row * ROOM_REC + 20) : GOSUB hud_num
        POKE HUDB + hud, 15 * 8 + #clr          ' /
        hud = hud + 1
        #num = PEEK(ROOMS + rl_row * ROOM_REC + 21) : GOSUB hud_num
        CALL ROW_PUT(2 + rl_row)
    NEXT rl_row
    GOSUB hud_new
    hud = 1 : cnt = 19 : #clr = C_WHITE
    val = PEEK(ROOMS + rl_cur * ROOM_REC + 22)
    IF val >= PH_WRITE AND val <= PH_RESULT THEN
        #adr = VARPTR txt_round(0) : GOSUB hud_text
        #num = PEEK(ROOMS + rl_cur * ROOM_REC + 23) : GOSUB hud_num
    ELSEIF val = PH_OVER THEN
        #adr = VARPTR txt_done(0) : GOSUB hud_text
    ELSE
        #adr = VARPTR txt_free(0) : GOSUB hud_text
    END IF
    CALL ROW_PUT(10)
END

txt_round:
    ASM DECLE "They play: round ", 0
txt_done:
    ASM DECLE "A game just ended", 0
txt_free:
    ASM DECLE "Waiting for players", 0
