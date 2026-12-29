' ===========================================================================
' input.bas -- the hand controllers and, with an ECS, its keyboard, read in
' the frame handler (io.asm's READ_INPUT).
'
' A controller reports one byte, which carries the disc, the keypad and the
' side buttons at once: a key grounds one row line (bits 5-7) and one column
' line (bits 0-3); a button two row lines; the disc only bits 0-4. So the
' row bits say which it is: none, the disc; one, a key (its disc bits are
' the key's, not the disc's); two or three, a button, with the disc beside
' it. A byte is believed once it has held for two frames (a press closes
' its lines one at a time). Both controllers play.
'
' Keys queue up (KEYQ), so none is lost while a pass is long. The keypad's
' are K_PAD plus their ASCII, for edit.bas to make letters of; the
' keyboard's are ASCII as they are.
'
' TEST_HOOK ($A5 at TEST_HOOK, the byte at TEST_HOOK + 1; the keyboard's
' seven lines from TEST_HOOK + 6) replaces the controllers, for the rigs
' (tools/intvsim/intvsim.py). (FujiNet Golf's.)
' ===========================================================================

    CONST IN_UP    = 1
    CONST IN_DOWN  = 2
    CONST IN_LEFT  = 4
    CONST IN_RIGHT = 8
    CONST KEY_NONE   = 0
    CONST KEY_BACK   = 8        ' the keyboard's left arrow
    CONST KEY_RETURN = 13
    CONST KEY_ESC    = 27
    CONST K_PAD      = 128
    CONST K_0        = 176      ' the keypad's: 0 to 9,
    CONST K_1        = 177
    CONST K_9        = 185
    CONST K_ENTER    = 141
    CONST K_CLEAR    = 155
    CONST BTN_TOP    = 1        ' the top buttons
    CONST BTN_LEFT   = 2        ' lower left
    CONST BTN_RIGHT  = 4        ' lower right

    DIM inp_dir                 ' held (the frame handler's)
    DIM ev_btn, ev_key, ev_dir  ' pressed since the last input_take (ev_btn: BTN_* bits; ev_dir: IN_*)
    DIM in_last, in_dir, in_btn, in_key     ' the controllers: the byte, and what it holds
    DIM in_b0, in_k0, l_btn, l_dir          ' what was held a frame ago; the presses latched
    DIM kq_in, kq_out           ' KEYQ: where the next key goes, and which is next
    DIM kb_on, kb_dir           ' the keyboard: there; its arrows held
    DIM kq_hold                 ' keys stay in KEYQ meanwhile (a line is waiting to go out)
    DIM held_n                  ' passes a key that repeats has been down

' input_take: the presses since the last time into ev_btn and ev_dir, and
' the next key into ev_key (a push of the disc counts even if a slow pass
' never saw it held).
input_take: PROCEDURE
    ASM DIS
    ev_btn = l_btn : l_btn = 0
    ev_dir = l_dir : l_dir = 0
    ASM EIS
    GOSUB key_take
    ' CLEAR and the keyboard's left arrow repeat
    IF in_key = K_CLEAR OR (kb_dir AND IN_LEFT) <> 0 THEN
        held_n = held_n + 1
        IF held_n >= 30 THEN
            held_n = 26
            IF ev_key = KEY_NONE THEN ev_key = KEY_BACK
        END IF
    ELSE
        held_n = 0
    END IF
END

key_take: PROCEDURE
    ev_key = KEY_NONE
    IF kq_out <> kq_in AND kq_hold = 0 THEN
        ev_key = PEEK(KEYQ + kq_out)
        kq_out = (kq_out + 1) AND 15
    END IF
END

' The disc's 16 directions (bits 0-4) as 8: a diagonal only at its own
' notch, the notches either side of a straight one the straight way.
disc_tab:
    DATA 0, 2, 8, 2, 1, 0, 8, 0, 4, 4, 0, 0, 1, 0, 0, 0
    DATA 0, 2, 8, 10, 1, 0, 9, 0, 4, 6, 0, 0, 5, 0, 0, 0

' The keypad: (byte / 32) * 16 + (byte AND 15) to the key (K_PAD + ASCII;
' CLEAR is ESC's, ENTER RETURN's). Column: bit 7 left, 6 middle, 5 right;
' row: bit 0-3.
key_tab:
    DATA 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0             ' (no column)
    DATA 0, 179, 182, 0, 185, 0, 0, 0, 141, 0, 0, 0, 0, 0, 0, 0     ' right: 3 6 9 ENTER
    DATA 0, 178, 181, 0, 184, 0, 0, 0, 176, 0, 0, 0, 0, 0, 0, 0     ' middle: 2 5 8 0
    DATA 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    DATA 0, 177, 180, 0, 183, 0, 0, 0, 155, 0, 0, 0, 0, 0, 0, 0     ' left: 1 4 7 CLEAR
