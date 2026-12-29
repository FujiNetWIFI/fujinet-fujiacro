' ===========================================================================
' edit.bas -- a line typed on the keypad (T9, a letter at a time, or
' digits) or on the ECS's keyboard, a key a pass: nothing waits here, the
' game goes on.
'
' T9: a key a letter. The word shown is the likeliest that the keys can
' mean; while a phrase is being written, the likeliest that begins with the
' letter its word must (t9_want). The disc goes through the others, longer
' ones too (down, up), and to its right the word is taken whole, with a
' space. 0 is a space; 1 punctuation, a press for each.
' abc: a key pressed again soon turns to its next letter.
' 123: digits, for a vote.
' The top and the lower left buttons go from one to the next.
'
' The line is TYPED's first ed_n letters. Those from ed_fix on are not
' settled yet: T9's word, or the letter still turning.
' ===========================================================================

    CONST MODE_T9  = 0
    CONST MODE_ABC = 1
    CONST MODE_NUM = 2
    CONST MT_WAIT  = 48         ' jiffies a letter can still turn
    CONST T9_MOST  = 15         ' keys a word (T9STK's room)

    CONST ED_NONE   = 0         ' ed_ev: what a pass did: nothing,
    CONST ED_CHANGE = 1         ' the line or the mode changed,
    CONST ED_ENTER  = 2         ' ENTER,
    CONST ED_ESC    = 3         ' CLEAR or ESC with nothing typed,
    CONST ED_BAD    = 4         ' a key no word has there, or no room

    DIM ed_n, ed_fix, ed_max, ed_mode, ed_ev
    DIM ed_name                 ' a player's name: capitals and digits
    DIM ed_pad                  ' the keypad has been used (with an ECS, its strip shows only then)
    DIM ed_over                 ' the player chose the mode: it stays (play.bas)
    DIM t9_n, t9_pick, t9_want  ' T9's word: its keys, whether it is taken whole, the letter it must begin with
    DIM mt_key, mt_i            ' the turning letter: its key (NONE: none), which it is
    DIM #t9_at, #t9_go, #mt_t, #ed_del
    UNSIGNED #mt_t, #ed_del

ed_reset: PROCEDURE
    ed_n = 0 : ed_fix = 0 : t9_n = 0 : mt_key = NONE
END

' ed_commit: what is on the line is settled.
ed_commit: PROCEDURE
    ed_fix = ed_n : t9_n = 0 : mt_key = NONE
END

' ed_add: chr onto the line, settled.
ed_add: PROCEDURE
    IF ed_n >= ed_max THEN ed_ev = ED_BAD : RETURN
    POKE TYPED + ed_n, chr
    ed_n = ed_n + 1 : ed_fix = ed_n
    ed_ev = ED_CHANGE
END

' ed_answer: val = 1 while the line is a phrase for the letters (once one
' is in, a line is more likely talk).
ed_answer: PROCEDURE
    val = 0
    IF ed_name THEN RETURN
    IF PEEK(ST + O_PHASE) <> PH_WRITE OR PEEK(ST + O_MINE) <> 0 THEN RETURN
    IF ed_fix <> 0 AND PEEK(TYPED) = 46 THEN RETURN
    val = 1
END

' ed_caps: val = 1 if the letter at ed_fix is a capital: the line's first,
' and each word's in a phrase.
ed_caps: PROCEDURE
    val = 1
    IF ed_name <> 0 OR ed_fix = 0 THEN RETURN
    IF ed_fix = 1 AND PEEK(TYPED) = 46 THEN RETURN
    GOSUB ed_answer
    IF val THEN IF PEEK(TYPED + ed_fix - 1) <> 32 THEN val = 0
END

' ed_pass: a pass: ev_key, ev_btn and ev_dir as input_take left them.
' ev_dir is 0 after if T9 took it.
ed_pass: PROCEDURE
    ed_ev = ED_NONE
    IF mt_key <> NONE THEN
        IF #frame_count - #mt_t >= MT_WAIT THEN GOSUB ed_commit : ed_ev = ED_CHANGE
    END IF
    IF ev_btn AND (BTN_TOP + BTN_LEFT) THEN
        GOSUB ed_commit
        ed_mode = ed_mode + 1
        IF ed_mode > MODE_NUM THEN ed_mode = MODE_T9
        IF ed_name <> 0 AND ed_mode = MODE_T9 THEN ed_mode = MODE_ABC
        ed_pad = 1 : ed_over = 1
        ed_ev = ED_CHANGE
    END IF
    IF t9_n <> 0 AND ev_dir <> 0 THEN GOSUB t9_disc
    IF ev_key = KEY_NONE THEN RETURN
    IF ev_key < K_PAD THEN
        IF ev_key <> KEY_BACK THEN GOSUB ed_commit
        IF ev_key = KEY_BACK THEN
            GOSUB ed_back
        ELSEIF ev_key = KEY_RETURN THEN
            ed_ev = ED_ENTER
        ELSEIF ev_key = KEY_ESC THEN
            IF ed_n THEN GOSUB ed_reset : ed_ev = ED_CHANGE ELSE ed_ev = ED_ESC
        ELSE
            chr = ev_key
            IF ed_name THEN GOSUB ed_name_chr
            IF chr THEN GOSUB ed_add
        END IF
        RETURN
    END IF
    ed_pad = 1
    IF ev_key = K_ENTER THEN
        GOSUB ed_commit
        ed_ev = ED_ENTER
    ELSEIF ev_key = K_CLEAR THEN
        IF ed_n THEN
            GOSUB ed_back
        ELSEIF #frame_count - #ed_del >= 45 THEN    ' (not one press too many while deleting)
            ed_ev = ED_ESC
        END IF
    ELSEIF ed_mode = MODE_NUM OR (ed_name <> 0 AND ev_key <= K_1) THEN
        GOSUB ed_commit
        chr = ev_key - K_PAD : GOSUB ed_add
    ELSEIF ed_mode = MODE_ABC THEN
        GOSUB mt_press
    ELSEIF ev_key = K_0 THEN
        GOSUB ed_commit
        chr = 32 : GOSUB ed_add
    ELSEIF ev_key = K_1 THEN
        IF mt_key = NONE THEN GOSUB ed_commit
        GOSUB mt_press
    ELSE
        IF mt_key <> NONE THEN GOSUB ed_commit
        GOSUB t9_press
    END IF
END

' ed_name_chr: chr as a name has it, 0 if it can't.
ed_name_chr: PROCEDURE
    IF chr >= 97 AND chr <= 122 THEN chr = chr - 32
    IF (chr >= 65 AND chr <= 90) OR (chr >= 48 AND chr <= 57) THEN RETURN
    chr = 0
END

' ed_back: T9's last key taken back, or the line's last letter.
ed_back: PROCEDURE
    #ed_del = #frame_count
    IF ed_n = 0 THEN RETURN
    ed_ev = ED_CHANGE
    IF t9_n > 1 THEN
        t9_n = t9_n - 1
        POKE T9LO, PEEK(T9STK + t9_n * 2)
        POKE T9HI, PEEK(T9STK + t9_n * 2 + 1)
        t9_pick = 0
        GOSUB t9_choose
        RETURN
    END IF
    IF t9_n THEN ed_n = ed_fix ELSE ed_n = ed_n - 1
    GOSUB ed_commit
END

' ---- a letter at a time --------------------------------------------------------

' each key's letters in turn, from mt_at of it to the next's
mt_let:
    DATA 32, 48
    DATA 46, 44, 63, 33, 39, 45, 47, 58, 34, 38, 49
    DATA 97, 98, 99, 50
    DATA 100, 101, 102, 51
    DATA 103, 104, 105, 52
    DATA 106, 107, 108, 53
    DATA 109, 110, 111, 54
    DATA 112, 113, 114, 115, 55
    DATA 116, 117, 118, 56
    DATA 119, 120, 121, 122, 57
mt_at:
    DATA 0, 2, 13, 17, 21, 25, 29, 33, 38, 42, 47

mt_press: PROCEDURE
    tmp = ev_key - K_0
    IF mt_key = tmp THEN
        mt_i = mt_i + 1
        IF mt_i >= mt_at(tmp + 1) THEN mt_i = mt_at(tmp)
    ELSE
        GOSUB ed_commit
        IF ed_n >= ed_max THEN ed_ev = ED_BAD : RETURN
        ed_n = ed_n + 1
        mt_key = tmp
        mt_i = mt_at(tmp)
    END IF
    chr = mt_let(mt_i)
    IF chr >= 97 THEN GOSUB ed_caps : IF val THEN chr = chr - 32
    POKE TYPED + ed_fix, chr
    #mt_t = #frame_count
    ed_ev = ED_CHANGE
END

' ---- T9 --------------------------------------------------------------------------

t9_press: PROCEDURE
    IF t9_n = 0 THEN
        IF ed_n >= ed_max THEN ed_ev = ED_BAD : RETURN
        CALL T9_ALL
        t9_want = 0
        GOSUB ed_answer
        IF val <> 0 AND ed_fix <> 0 THEN IF PEEK(TYPED + ed_fix - 1) <> 32 THEN val = 0
        IF val THEN
            tmp = USR WORDS(ed_fix)
            IF tmp < PEEK(ST + O_NLET) THEN t9_want = PEEK(ST + O_LETTERS + tmp) - 64
        END IF
    END IF
    IF t9_n >= T9_MOST OR ed_fix + t9_n >= ed_max THEN ed_ev = ED_BAD : RETURN
    tmp = ev_key - K_0
    #t9_at = USR T9_FIRST(t9_n, tmp)
    #t9_go = USR T9_FIRST(t9_n, tmp + 1)
    IF #t9_at = #t9_go THEN ed_ev = ED_BAD : GOSUB t9_choose : RETURN    ' (no word goes on so)
    POKE T9STK + t9_n * 2, PEEK(T9LO)
    POKE T9STK + t9_n * 2 + 1, PEEK(T9HI)
    POKE T9LO, #t9_at
    POKE T9HI, #t9_go
    t9_n = t9_n + 1
    t9_pick = 0
    ed_ev = ED_CHANGE
    GOSUB t9_choose
END

' t9_choose: the likeliest word of the run, onto the line.
t9_choose: PROCEDURE
    IF t9_n = 0 THEN RETURN
    #t9_at = USR T9_SEEK(t9_want)
    IF #t9_at = 0 THEN t9_want = 0 : #t9_at = PEEK(T9LO)
    GOSUB t9_line
END

' t9_line: the word at #t9_at after the settled letters: as much of it as
' was typed, or (t9_pick) all.
t9_line: PROCEDURE
    cnt = USR T9_WORD(#t9_at)
    chr = PEEK(CWORD)
    IF cnt = 1 AND chr = 105 THEN chr = 73      ' (I)
    IF t9_pick = 0 THEN cnt = t9_n
    IF ed_fix + cnt > ed_max THEN cnt = ed_max - ed_fix
    CALL COPYB(CWORD, TYPED + ed_fix, cnt)
    ed_n = ed_fix + cnt
    GOSUB ed_caps
    IF val <> 0 AND chr >= 97 THEN chr = chr - 32
    POKE TYPED + ed_fix, chr
END

t9_disc: PROCEDURE
    IF ev_dir AND IN_DOWN THEN
        IF t9_pick = 0 AND USR T9_WORD(#t9_at) > t9_n THEN val = 0 ELSE val = 1
        IF val THEN #t9_at = USR T9_STEP(#t9_at, t9_want, 0)
    ELSEIF ev_dir AND IN_UP THEN
        #t9_at = USR T9_STEP(#t9_at, t9_want, 1)
    ELSEIF (ev_dir AND IN_RIGHT) = 0 THEN
        ev_dir = 0
        RETURN
    END IF
    t9_pick = 1
    GOSUB t9_line
    ed_ev = ED_CHANGE
    IF ev_dir AND IN_RIGHT THEN
        GOSUB ed_commit
        IF ed_n < ed_max THEN chr = 32 : GOSUB ed_add
    END IF
    ev_dir = 0
END

' ---- on the screen -----------------------------------------------------------------

' ed_line: the line in HUDB after its mark, its end if it is long; what is
' not settled yellow; the cursor.
ed_line: PROCEDURE
    GOSUB hud_new
    POKE HUDB, 30 * 8 + C_WHITE                 ' >
    tmp = 0
    IF ed_n > 18 THEN tmp = ed_n - 18
    cnt = 0
    IF ed_fix > tmp THEN cnt = ed_fix - tmp
    IF cnt THEN CALL TXT_PUT(TYPED + tmp, HUDB + 1, cnt, C_WHITE)
    IF tmp + cnt < ed_n THEN CALL TXT_PUT(TYPED + tmp + cnt, HUDB + 1 + cnt, ed_n - tmp - cnt, C_YELLOW)
    POKE HUDB + 1 + ed_n - tmp, $0800 + C_WHITE ' the cursor: an underscore
END

' ed_strip: the mode, and T9's words: the one on the line, then the next.
' hud after: how much of the row is taken.
ed_strip: PROCEDURE
    GOSUB hud_new
    IF kb_on <> 0 AND ed_pad = 0 THEN RETURN
    #adr = VARPTR ed_tags(ed_mode * 4) : cnt = 4 : #clr = C_WHITE : GOSUB hud_text
    hud = 4
    IF t9_n = 0 THEN RETURN
    #t9_go = #t9_at
    #clr = C_YELLOW
    DO
        cnt = USR T9_WORD(#t9_go)
        IF hud + cnt > 20 AND hud > 4 THEN EXIT DO
        #adr = CWORD : GOSUB hud_text
        hud = hud + 1
        #clr = C_TAN
        IF hud >= 19 THEN EXIT DO
        #t9_go = USR T9_STEP(#t9_go, t9_want, 0)
    LOOP WHILE #t9_go <> #t9_at
END

ed_tags:
    DATA 84, 57, 0, 0, 97, 98, 99, 0, 49, 50, 51, 0     ' T9 abc 123
