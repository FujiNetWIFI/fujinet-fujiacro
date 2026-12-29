' ===========================================================================
' main.bas -- FujiAcro for the Intellivision and the FujiNet cartridge:
' write a phrase for the letters, vote for the best; as src/main.c.
'
' The appkeys (the lobby's, or our own from last time) say who we are and
' which room; without them, the title, the name and the list of rooms.
' Leaving a room goes back to the rooms.
'
' There is no C compiler for the CP1610, so this is the client again in
' IntyBASIC 1.5 (src/intv/Makefile builds it) with its hot paths in CP1610
' assembly, after FujiNet Golf's Intellivision client. Memory: memory.bas.
' ===========================================================================

    OPTION MAP 2
    OPTION EXPLICIT ON
    ASM CFGVAR "name" = "FujiAcro"
    ASM CFGVAR "short_name" = "FujiAcro"
    ASM CFGVAR "year" = 2026
    ASM CFGVAR "ecs_compat" = 2

    GOTO boot

    INCLUDE "memory.bas"
    INCLUDE "proto.bas"
    ' MAP 2's windows (the Makefile cuts them to what checkcfg.py allows):
    '   5 $4810-$4FFF  the default server, the sounds
    '   0 $5000-$6FFF  the link, input, the appkeys, the main loop
    '   1 $A000-$B7FF  the screens
    '   2 $C040-$DFFF  the dictionary
    '   3 $F000-$F7FF  IntyBASIC's own (its epilogue)
    SEGMENT 5
    INCLUDE "config.bas"
    ASM INCLUDE "snd.asm"
    ASM INCLUDE "sfx.asm"
    SEGMENT 2
    ASM INCLUDE "dict.asm"
    SEGMENT 0
    INCLUDE "fujinet.bas"
    INCLUDE "nstrans.bas"
    INCLUDE "isr.bas"
    INCLUDE "input.bas"
    INCLUDE "sound.bas"
    INCLUDE "screen.bas"
    INCLUDE "net.bas"
    INCLUDE "appkey.bas"
    ASM INCLUDE "netasm.asm"
    ASM INCLUDE "io.asm"
    ASM INCLUDE "text.asm"
    ASM INCLUDE "t9.asm"
    SEGMENT 1
    INCLUDE "edit.bas"
    INCLUDE "play.bas"
    INCLUDE "menus.bas"
    SEGMENT 0

    CONST JOIN_WAIT = 900       ' passes for the first STATE before giving up
    DIM shown, tries, #pr_t

' play_room: play in SRVTBL. tries: how often to dial for it without an
' answer. pr_ret = 1: come back to it (the link dropped); 0: we left, or it
' would not have us.
play_room: PROCEDURE
    GOSUB scr_begin
    PRINT AT 87 COLOR C_YELLOW, "Joining"
    #adr = SRVTBL : row = 6 : #clr = C_WHITE : GOSUB ccentre
    GOSUB net_open
    IF link = 0 THEN GOSUB msg_host : pr_ret = 0 : RETURN
    GOSUB play_reset
    GOSUB net_hello
    shown = 0 : #pr_t = 0
    DO
        GOSUB frame_wait
        GOSUB play_draw
        GOSUB input_take
        IF ev_btn AND BTN_RIGHT THEN GOSUB snd_toggle_mute
        IF shown = 0 AND net_heard <> 0 THEN
            shown = 1
            GOSUB play_enter
        END IF
        GOSUB net_poll
        IF net_r = NET_ERROR THEN
            GOSUB net_close
            GOSUB scr_begin
            PRINT AT 80 COLOR C_YELLOW, "The server said no:"
            IF net_err = ERR_NO_ROOM THEN
                PRINT AT 124 COLOR C_WHITE, "no such room"
            ELSE
                PRINT AT 122 COLOR C_WHITE, "update FujiAcro"
            END IF
            msg_t = 0 : GOSUB message_wait
            pr_ret = 0 : RETURN
        END IF
        IF net_r = NET_LOST THEN
            playing = 0 : kq_hold = 0
            IF shown THEN
                GOSUB scr_begin
                PRINT AT 82 COLOR C_YELLOW, "Connection lost"
                PRINT AT 124 COLOR C_WHITE, "Trying again"
                msg_t = 120 : GOSUB message_wait
                pr_ret = 1 : RETURN
            END IF
            tries = tries - 1
            IF tries = 0 THEN GOSUB msg_host : pr_ret = 0 : RETURN
            GOSUB net_open              ' (once more, from the top)
            IF link THEN
                GOSUB play_reset
                GOSUB net_hello
                #pr_t = 0
            END IF
        ELSEIF shown = 0 THEN
            #pr_t = #pr_t + 1
            IF #pr_t > JOIN_WAIT OR ev_key = K_CLEAR OR ev_key = KEY_ESC THEN
                GOSUB net_close
                GOSUB msg_host
                pr_ret = 0 : RETURN
            END IF
        ELSE
            IF net_r = NET_STATE THEN GOSUB play_state
            GOSUB play_pass
            IF pr_ret THEN
                playing = 0
                GOSUB net_close
                pr_ret = 0 : RETURN
            END IF
        END IF
    LOOP WHILE 1
END

' the GROM's underscore is an arrow: ours, GRAM card 0
und_card:
    BITMAP "........"
    BITMAP "........"
    BITMAP "........"
    BITMAP "........"
    BITMAP "........"
    BITMAP "........"
    BITMAP "#######."
    BITMAP "........"

' ---------------------------------------------------------------------------
boot:
    #id_seed = USR RAM_CLEAR    ' (the cartridge's RAM: what a reset or CONFIG left)
    FOR idx = 0 TO 15           ' the rigs' hook: off, whatever the RAM held
        POKE TEST_HOOK + idx, 0
    NEXT idx
    WAIT
    ON FRAME GOSUB frame_isr
    MODE 0, C_BLUE, C_BLACK, C_DKGRN, C_BLACK
    BORDER C_BLACK
    DEFINE 0, 1, und_card
    WAIT
    SOUND 0, 1, 0
    SOUND 1, 1, 0
    SOUND 2, 1, 0
    SOUND 4, 1, $38
    IF ECS.AVAILABLE THEN kb_on = 1
    ready = 1
    GOSUB fn_wait_mailbox
    IF fn_ok = 0 THEN
        GOSUB scr_begin
        PRINT AT 82 COLOR C_YELLOW, "No FujiNet found"
        PRINT AT 120 COLOR C_WHITE, "Is the cartridge in?"
        DO
            WAIT
        LOOP WHILE 1
    END IF
    GOSUB appkey_load
    IF rb(MYNAME) = 0 OR rb(SRVTBL) = 0 THEN
        GOSUB title
        IF rb(MYNAME) = 0 THEN
            GOSUB name_entry
            GOSUB appkey_save_name
        END IF
    END IF
main_loop:
    WHILE rb(SRVTBL) = 0
        GOSUB room_list
        GOSUB net_close
        IF val THEN GOSUB appkey_save_room ELSE GOSUB title
    WEND
    tries = 1
    DO
        GOSUB play_room
        tries = 5                       ' cut off: a while longer
    LOOP WHILE pr_ret
    GOSUB appkey_clear_room             ' left, or not let in
    GOTO main_loop
