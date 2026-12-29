' ===========================================================================
' screen.bas -- the screens' helpers: 20x12 cards in color stack mode, for
' the GROM's small letters. The stack is blue, then black: every screen's
' row 0 is a blue bar, and row 1's first card (its ADVANCE bit) goes on to
' the black. Whoever writes that card keeps the bit (ROW_PUT does).
' ===========================================================================

    DIM #loc, #clr              ' where text goes on the screen, and its color
    DIM #num                    ' num_put's number
    DIM hud                     ' the letters in HUDB so far

    CONST BTAB = $0200

' frame_wait: the next frame; #frame_count is #jiffy as the pass began.
    DIM #frame_count
    UNSIGNED #frame_count
frame_wait: PROCEDURE
    WAIT
    #frame_count = #jiffy
END

' tick: a frame of a menu: wait, the presses. The lower right button turns
' the sound off and on everywhere.
tick: PROCEDURE
    GOSUB frame_wait
    GOSUB input_take
    IF ev_btn AND BTN_RIGHT THEN GOSUB snd_toggle_mute
END

' scr_begin: a new screen: blank, a blue bar on top.
scr_begin: PROCEDURE
    WAIT
    CALL FILLW(BTAB, 240, 0)
    POKE BTAB + 20, ADVANCE
END

' ccentre: the 0-ended text at #adr (20 at most) centered on row `row`.
ccentre: PROCEDURE
    kdx = 0
    WHILE kdx < 20
        IF rb(#adr + kdx) = 0 THEN EXIT WHILE
        kdx = kdx + 1
    WEND
    CALL TXT_PUT(#adr, BTAB + row * 20 + (20 - kdx) / 2, 20, #clr)
END

' hud_new: a row to make in HUDB; hud_text: the 0-ended text at #adr (cnt at
' most) onto it in #clr; hud_num: #num in decimal.
hud_new: PROCEDURE
    CALL FILLW(HUDB, 20, 0)
    hud = 0
END

hud_text: PROCEDURE
    IF hud + cnt > 20 THEN cnt = 20 - hud
    hud = hud + USR TXT_PUT(#adr, HUDB + hud, cnt, #clr)
END

hud_num: PROCEDURE
    #loc = HUDB + hud
    GOSUB num_put
    hud = hud + cnt
END

' num_put: #num in decimal at address #loc, color #clr; cnt = its digits.
num_put: PROCEDURE
    cnt = 0
    FOR jdx = 0 TO 4
        #wrd = pow10(jdx)
        chr = 0
        WHILE #num >= #wrd
            #num = #num - #wrd : chr = chr + 1
        WEND
        IF chr <> 0 OR cnt <> 0 OR jdx = 4 THEN
            POKE #loc + cnt, (16 + chr) * 8 + #clr
            cnt = cnt + 1
        END IF
    NEXT jdx
END

' message_wait: the screen as the caller drew it, for msg_t passes, or
' (msg_t 0) until a button or a key.
    DIM msg_t
message_wait: PROCEDURE
    IF msg_t = 0 THEN PRINT AT 184 COLOR C_TAN, "Press ENTER"
    DO
        GOSUB tick
        IF msg_t THEN
            msg_t = msg_t - 1
            IF msg_t = 0 THEN EXIT DO
        ELSE
            IF (ev_btn AND (BTN_TOP + BTN_LEFT)) <> 0 OR (ev_key <> KEY_NONE AND ev_key <> KEY_BACK) THEN EXIT DO
        END IF
    LOOP WHILE 1
END

' msg_host: no answer from the host; until a key.
msg_host: PROCEDURE
    GOSUB scr_begin
    PRINT AT 83 COLOR C_YELLOW, "No answer from"
    #adr = SRVHOST : row = 6 : #clr = C_WHITE : GOSUB ccentre
    msg_t = 0 : GOSUB message_wait
END
