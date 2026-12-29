' ===========================================================================
' memory.bas -- the cartridge RAM map, the colors, and the variables and
' helpers every file shares. IntyBASIC is single-pass: a CONST, DIM or
' DEF FN comes before its first use, so this file is included first.
'
' IntyBASIC has about 220 8-bit and 50 16-bit variables and a small stack
' shared with the frame handler. Everything tabular lives in the FujiNet
' cartridge's RAM, $8000-$9BFF, asked for 16 bits wide (fujinet.bas): a
' byte is a word here (its upper bits 0), and a row of chat the display
' words that show it. A console reset leaves it as it was (and CONFIG ran
' in it first): boot clears it. (After FujiNet Golf's.)
'
' Nothing goes at $8000-$803F: the STIC takes a write there for one of its
' own registers ($00-$3F) while the screen is blank.
' ===========================================================================

    CONST STAGE    = $8080      ' 121: the one being patched
    CONST NBUF     = $8100      ' 136: the frame decoded (type, payload, sums),
    CONST NBUF_END = $8188      ' and 256 words of slack after, for a garbled one
    CONST TXQ      = $8290      ' 160: encoded frames waiting to go out
    CONST TXQ_MAX  = 160
    CONST RAWB     = $8330      ' 80: a frame being encoded: type, payload
    CONST ACTB     = $8380      ' 72: the action not acknowledged yet: seq, act, its bytes
    CONST ROOMS    = $83C8      ' 192: the room list, ROOM_REC a room
    CONST AKBUF    = $8488      ' 72: an AppKey read or written
    CONST MYNAME   = $84D0      ' 9: our name, 0 ended
    CONST SRVTBL   = $84D9      ' 9: the room, 0 ended
    CONST SRVHOST  = $84E2      ' 64: the server's host, 0 ended
    CONST STXT     = $8522      ' 48: text built for the screen, 0 ended
    CONST TYPED    = $8560      ' 72: the line being typed (edit.bas)
    CONST SEATSH   = $85A8      ' 101: the seats as the scores last showed them, and ours
    CONST BYSC     = $8610      ' 10: the seats taken, the best score first
    CONST HUDB     = $8620      ' 20: a row of words being made, put on the screen whole
    CONST KEYQ     = $8640      ' 16: keys pressed and not taken yet (io.asm)
    CONST T9LO     = $8650      ' t9.asm's: the range of the dictionary that fits the digits,
    CONST T9HI     = $8651
    CONST T9WRD    = $8652      ' and what its search looks at: a letter's word in an entry,
    CONST T9REM    = $8653      ' its place in that word,
    CONST T9DIG    = $8654      ' the digit wanted,
    CONST T9SLO    = $8655      ' and what is left to search
    CONST T9SHI    = $8656
    CONST T9STK    = $8660      ' 32: the range before each digit (its two ends)
    CONST CWORD    = $8690      ' 24: a word out of the dictionary, 0 ended
    CONST NV_RXP   = $8700      ' the link's (nstrans.bas, DECODE): the bytes read and not decoded,
    CONST NV_RXE   = $8701
    CONST NV_DECP  = $8702      ' the frame being decoded, where this pass stops,
    CONST NV_DECE  = $8703
    CONST NV_S1    = $8704      ' its sums
    CONST NV_S2    = $8705
    CONST SX_P0    = $8706      ' sfx.asm's: each channel's next step (B, C),
    CONST SX_P1    = $8707
    CONST SX_N0    = $8708      ' the jiffies left of its step
    CONST SX_N1    = $8709
    CONST KB_SCN   = $8720      ' 8: the ECS keyboard's lines as last scanned (io.asm: seven of them),
    CONST KB_STB   = $8728      ' 8: and as believed (two scans alike)
    CONST CHATB    = $8800      ' 2560: CHAT_KEEP rows of chat, twenty display words each
    CONST CHAT_KEEP = 128       ' (a power of two)
    CONST ST       = $9200      ' 121: the last whole STATE
    CONST RAM_END  = $9BF0      ' (boot clears up to here)
    CONST TEST_HOOK = $9BF0     ' 16: the rigs' (io.asm)

    ' ---- Intellivision colors: a letter of the GROM's takes the first eight ---
    CONST C_BLACK  = 0
    CONST C_BLUE   = 1
    CONST C_RED    = 2
    CONST C_TAN    = 3
    CONST C_DKGRN  = 4
    CONST C_GREEN  = 5
    CONST C_YELLOW = 6
    CONST C_WHITE  = 7
    CONST ADVANCE  = $2000      ' a card that takes the color stack's next background

    ' ---- the screen --------------------------------------------------------------
    CONST CHAT_TOP  = 2
    CONST CHAT_ROWS = 8
    CONST INPUT_ROW = 10
    CONST FOOT_ROW  = 11

    ' A cartridge RAM byte (and a mailbox one: their upper bits aren't 0).
    DEF FN rb(adr) = (PEEK(adr) AND 255)

    CONST NONE = 255

    ' shared between files (IntyBASIC is single-pass: declared before any use)
    DIM pr_ret
    DIM #srv_port
    DIM #id_seed                ' what the RAM held at power-up, summed (net.bas)

    ' Main-loop scratch (never the frame handler's)
    DIM idx, jdx, kdx, cnt, chr, row, tmp, val
    DIM #adr, #val, #wrd
    UNSIGNED #val, #wrd
