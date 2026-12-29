;; ===========================================================================
;; text.asm -- words onto the screen and into rows of chat, and the counting
;; IntyBASIC is slow at. The screen is in color stack mode, where the GROM's
;; small letters show: a card is (ASCII - 32) * 8 plus a color of the first
;; eight. The GROM has an arrow for the underscore: GRAM card 0 is ours.
;; ===========================================================================

;; TXT_PUT(src, dst, n, clr): USR: the 0-ended text at src (a byte a word),
;; n letters at most, as cards from dst in the color clr. Returns how many.
TXT_PUT: PROC
        PSHR    R5
        MOVR    R0, R4
        MOVR    R1, R5
        CLRR    R1
        TSTR    R2
        BEQ     @@end
@@chr:  MVI@    R4, R0
        ANDI    #255, R0
        BEQ     @@end
        SUBI    #32, R0
        BNC     @@bad
        CMPI    #63, R0
        BEQ     @@und
        CMPI    #95, R0
        BNC     @@put
@@bad:  CLRR    R0
        B       @@put
@@und:  MVII    #$0100, R0              ; the underscore: GRAM card 0
@@put:  SLL     R0, 2
        SLL     R0, 1
        ADDR    R3, R0
        MVO@    R0, R5
        INCR    R1
        DECR    R2
        BNEQ    @@chr
@@end:  MOVR    R1, R0
        PULR    PC
        ENDP

;; FILLW(dst, n, word): n words from dst.
FILLW:  PROC
        MOVR    R0, R4
        TSTR    R1
        BEQ     @@end
@@lop:  MVO@    R2, R4
        DECR    R1
        BNEQ    @@lop
@@end:  JR      R5
        ENDP

;; ROW_PUT(row): the row made in HUDB onto the screen's row, whole. Row 1's
;; first card takes the stack's next color: blue above it, black from there.
ROW_PUT: PROC
        PSHR    R5
        MOVR    R0, R3
        SLL     R0, 2                   ; row * 20 = row * 16 + row * 4
        MOVR    R0, R2
        SLL     R0, 2
        ADDR    R2, R0
        ADDI    #$0200, R0
        MOVR    R0, R5
        MVII    #const_HUDB, R4
        MVII    #20, R1
        CMPI    #1, R3
        BNEQ    @@lop
        MVI@    R4, R0
        XORI    #const_ADVANCE, R0
        MVO@    R0, R5
        DECR    R1
@@lop:  MVI@    R4, R0
        MVO@    R0, R5
        DECR    R1
        BNEQ    @@lop
        PULR    PC
        ENDP

;; SLOT(row): USR: where the chat's row `row` (counted from the first) is kept.
SLOT:   PROC
        ANDI    #const_CHAT_KEEP - 1, R0
        SLL     R0, 2
        MOVR    R0, R1
        SLL     R0, 2
        ADDR    R1, R0
        ADDI    #const_CHATB, R0
        JR      R5
        ENDP

;; CHAT_SHOW(top): the chat's rows from `top` on, over the screen's eight.
CHAT_SHOW: PROC
        PSHR    R5
        MOVR    R0, R3
        MVII    #$0200 + const_CHAT_TOP * 20, R2
@@row:  MOVR    R3, R0
        CALL    SLOT                    ; (R1 used)
        MOVR    R0, R4
        MOVR    R2, R5
        MVII    #20, R1
@@lop:  MVI@    R4, R0
        MVO@    R0, R5
        DECR    R1
        BNEQ    @@lop
        INCR    R3
        ADDI    #20, R2
        CMPI    #$0200 + (const_CHAT_TOP + const_CHAT_ROWS) * 20, R2
        BNEQ    @@row
        PULR    PC
        ENDP

;; SAME(a, b, n): USR: 1 if the n words at a and b are alike.
SAME:   PROC
        PSHR    R5
        MOVR    R0, R4
        MOVR    R1, R5
@@lop:  MVI@    R4, R0
        CMP@    R5, R0
        BNEQ    @@no
        DECR    R2
        BNEQ    @@lop
        MVII    #1, R0
        PULR    PC
@@no:   CLRR    R0
        PULR    PC
        ENDP

;; MATCHED(n): USR: how many of the letters the words of TYPED's first n
;; answer, in turn (play.c's matched). A word goes by its first letter.
MATCHED: PROC
        PSHR    R5
        MOVR    R0, R3                  ; letters of the line left
        MVII    #const_TYPED, R4
        MVII    #const_ST + const_O_LETTERS, R5
        CLRR    R2                      ; answered so far
        TSTR    R3
        BEQ     @@end
@@gap:  MVI@    R4, R0                  ; looking for a word's first letter
        CMPI    #97, R0
        BNC     @@cap
        SUBI    #32, R0
@@cap:  CMPI    #65, R0
        BNC     @@skp
        CMPI    #91, R0
        BC      @@skp
        CMP     const_ST + const_O_NLET, R2
        BC      @@end                   ; (more words than letters)
        CMP@    R5, R0
        BNEQ    @@end
        INCR    R2
@@wrd:  DECR    R3                      ; the rest of it
        BEQ     @@end
        MVI@    R4, R0
        CMPI    #32, R0
        BNEQ    @@wrd
@@skp:  DECR    R3
        BNEQ    @@gap
@@end:  MOVR    R2, R0
        PULR    PC
        ENDP

;; WORDS(n): USR: how many words TYPED's first n letters hold.
WORDS:  PROC
        MOVR    R0, R3
        MVII    #const_TYPED, R4
        CLRR    R2
        MVII    #32, R1                 ; the letter before
        TSTR    R3
        BEQ     @@end
@@lop:  MVI@    R4, R0
        CMPI    #32, R0
        BEQ     @@nxt
        CMPI    #32, R1
        BNEQ    @@nxt
        INCR    R2
@@nxt:  MOVR    R0, R1
        DECR    R3
        BNEQ    @@lop
@@end:  MOVR    R2, R0
        JR      R5
        ENDP

;; RAM_CLEAR: USR: the cartridge's RAM, $8040 up to RAM_END, to 0 (a reset
;; leaves it as it was, and CONFIG ran in it before us). Returns the sum of
;; what it held.
RAM_CLEAR: PROC
        PSHR    R5
        MVII    #$8040, R4
        MOVR    R4, R5
        CLRR    R0
        CLRR    R2
        MVII    #const_RAM_END - $8040, R1
@@clr:  MVI@    R4, R3
        ADDR    R3, R2
        ADCR    R2
        MVO@    R0, R5
        DECR    R1
        BNEQ    @@clr
        MOVR    R2, R0
        PULR    PC
        ENDP
