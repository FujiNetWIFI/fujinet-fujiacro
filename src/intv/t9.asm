;; ===========================================================================
;; t9.asm -- the dictionary (gen/intv/dict.asm, from tools/intv/mkdict.py):
;; about 3,500 words in the order of the keys that type them, the common
;; ones first where the keys are the same. A word is three letters to 16
;; bits (bits 14-10, 9-5, 4-0; 1 is A, 0 none), bit 15 on its last.
;;
;; The words that begin with the digits typed are one run of it, from T9LO
;; up to T9HI, and the ones with no more letters than that come first. An
;; entry is known by its address.
;; ===========================================================================

;; T9_ALL: the run is the whole dictionary.
T9_ALL: PROC
        MVII    #T9_DICT, R0
        MVO     R0, const_T9LO
        MVII    #T9_DEND, R0
        MVO     R0, const_T9HI
        JR      R5
        ENDP

;; T9_FIRST(at, digit): USR: the run's first entry whose letter `at` (from
;; 0) is typed by `digit` or a higher one; T9HI if none. (Past a word's end
;; the digit is 0.) A binary search.
T9_FIRST: PROC
        PSHR    R5
        MVO     R1, const_T9DIG
        CLRR    R1
@@div:  CMPI    #3, R0
        BNC     @@rem
        SUBI    #3, R0
        INCR    R1
        B       @@div
@@rem:  MVO     R0, const_T9REM
        MVO     R1, const_T9WRD
        MVI     const_T9LO, R0
        MVO     R0, const_T9SLO
        MVI     const_T9HI, R0
        MVO     R0, const_T9SHI
@@lop:  MVI     const_T9SLO, R0
        MVI     const_T9SHI, R1
        SUBR    R0, R1
        BEQ     @@end
        SLR     R1, 1
        ADDR    R0, R1                  ; the middle,
@@bak:  CMPR    R0, R1                  ; back to its entry's start
        BEQ     @@got
        MOVR    R1, R4
        DECR    R4
        MVI@    R4, R2
        TSTR    R2
        BMI     @@got
        DECR    R1
        B       @@bak
@@got:  CALL    T9_DIGIT
        CMP     const_T9DIG, R0
        BC      @@high
        MOVR    R1, R4                  ; too low: on from the entry after
@@nxt:  MVI@    R4, R0
        TSTR    R0
        BPL     @@nxt
        MVO     R4, const_T9SLO
        B       @@lop
@@high: MVO     R1, const_T9SHI
        B       @@lop
@@end:  PULR    PC                      ; (R0: T9SLO)
        ENDP

;; T9_DIGIT: R0 = the key of entry R1's letter T9WRD * 3 + T9REM, 0 past its
;; end. R1 is kept; R2 and R4 used.
T9_DIGIT: PROC
        MOVR    R1, R4
        MVI     const_T9WRD, R2
@@wrd:  MVI@    R4, R0
        TSTR    R2
        BEQ     @@her
        DECR    R2
        TSTR    R0
        BPL     @@wrd
        CLRR    R0
        JR      R5
@@her:  MVI     const_T9REM, R2
        TSTR    R2
        BEQ     @@one
        DECR    R2
        BEQ     @@two
        B       @@map
@@one:  SWAP    R0
        SLR     R0, 2
        B       @@map
@@two:  SLR     R0, 2
        SLR     R0, 2
        SLR     R0, 1
@@map:  ANDI    #31, R0
        ADDI    #@@key, R0
        MOVR    R0, R4
        MVI@    R4, R0
        JR      R5
@@key:  DECLE   0, 2,2,2, 3,3,3, 4,4,4, 5,5,5, 6,6,6, 7,7,7,7, 8,8,8, 9,9,9,9
        DECLE   0, 0, 0, 0, 0
        ENDP

;; T9_SEEK(want): USR: the run's first entry that begins with letter `want`
;; (1 is A; 0 any), 0 if none does.
T9_SEEK: PROC
        PSHR    R5
        MOVR    R0, R1
        MVI     const_T9LO, R4
@@ent:  CMP     const_T9HI, R4
        BC      @@non
        MOVR    R4, R3
        MVI@    R4, R0
        MOVR    R0, R2
        TSTR    R1
        BEQ     @@hit
        SWAP    R0
        SLR     R0, 2
        ANDI    #31, R0
        CMPR    R1, R0
        BEQ     @@hit
@@skp:  TSTR    R2                      ; past its end
        BMI     @@ent
        MVI@    R4, R2
        B       @@skp
@@hit:  MOVR    R3, R0
        PULR    PC
@@non:  CLRR    R0
        PULR    PC
        ENDP

;; T9_STEP(entry, want, back): USR: the run's next entry (back: the one
;; before) that begins with `want`, round its ends; the same if no other.
T9_STEP: PROC
        PSHR    R5
        MOVR    R0, R3                  ; where we began
        TSTR    R2
        BNEQ    @@bck
@@fwd:  MOVR    R0, R4
@@fnx:  MVI@    R4, R2
        TSTR    R2
        BPL     @@fnx
        MOVR    R4, R0
        CMP     const_T9HI, R0
        BNC     @@fck
        MVI     const_T9LO, R0
@@fck:  CMPR    R3, R0
        BEQ     @@end
        CALL    @@is
        TSTR    R2
        BNEQ    @@fwd
@@end:  PULR    PC
@@bck:  CMP     const_T9LO, R0
        BNEQ    @@bin
        MVI     const_T9HI, R0
@@bin:  DECR    R0                      ; its last word; back to its first
@@bst:  CMP     const_T9LO, R0
        BEQ     @@bck2
        MOVR    R0, R4
        DECR    R4
        MVI@    R4, R2
        TSTR    R2
        BMI     @@bck2
        DECR    R0
        B       @@bst
@@bck2: CMPR    R3, R0
        BEQ     @@end
        CALL    @@is
        TSTR    R2
        BNEQ    @@bck
        PULR    PC
        ; R2 = 0: entry R0 begins with R1 (or R1 is 0). R4 used.
@@is:   MOVR    R1, R2
        BEQ     @@yes
        MOVR    R0, R4
        MVI@    R4, R2
        SWAP    R2
        SLR     R2, 2
        ANDI    #31, R2
        XORR    R1, R2
@@yes:  JR      R5
        ENDP

;; T9_WORD(entry): USR: its letters (small) at CWORD, 0 ended; their count.
T9_WORD: PROC
        PSHR    R5
        MOVR    R0, R4
        MVII    #const_CWORD, R5
        CLRR    R3
@@wrd:  MVI@    R4, R1
        MOVR    R1, R0
        SWAP    R0
        SLR     R0, 2
        ANDI    #31, R0
        BEQ     @@end
        ADDI    #96, R0
        MVO@    R0, R5
        INCR    R3
        MOVR    R1, R0
        SLR     R0, 2
        SLR     R0, 2
        SLR     R0, 1
        ANDI    #31, R0
        BEQ     @@end
        ADDI    #96, R0
        MVO@    R0, R5
        INCR    R3
        MOVR    R1, R0
        ANDI    #31, R0
        BEQ     @@end
        ADDI    #96, R0
        MVO@    R0, R5
        INCR    R3
        TSTR    R1
        BPL     @@wrd
@@end:  CLRR    R0
        MVO@    R0, R5
        MOVR    R3, R0
        PULR    PC
        ENDP
