;; ===========================================================================
;; sfx.asm -- the sounds on the PSG (sound.bas's snd_cue). Two channels: the
;; game's on voice B, the talk's and the clock's on voice C. The steps are
;; made from the Atari's (tools/intv/mksfx.py): a tone's period, then its
;; jiffies << 4 | its volume; 0, 0 ends it. (The engine is FujiNet Golf's,
;; its tones alone.)
;;
;; The PSG: B $1F1 (period low), $1F5 (high), $1FC (volume); C $1F2, $1F6, $1FD.
;; ===========================================================================

;; SFX_CUE(id): sound id (SND_*), on its channel.
SFX_CUE: PROC
        MOVR    R0, R1
        ADDI    #sx_cues, R0
        MOVR    R0, R4
        MVI@    R4, R0
        CLRR    R2
        SUBI    #const_SND_DEAL, R1     ; the phases' sounds: voice B
        BNC     @@talk
        CMPI    #const_SND_OVER - const_SND_DEAL + 1, R1
        BC      @@talk
        DIS
        MVO     R2, const_SX_N0
        MVO     R0, const_SX_P0
        EIS
        JR      R5
@@talk: DIS
        MVO     R2, const_SX_N1
        MVO     R0, const_SX_P1
        EIS
        JR      R5
        ENDP

;; SFX_STOP: both quiet.
SFX_STOP: PROC
        CLRR    R0
        DIS
        MVO     R0, const_SX_P0
        MVO     R0, const_SX_P1
        MVO     R0, $1FC
        MVO     R0, $1FD
        EIS
        JR      R5
        ENDP

;; SFX_ISR: a jiffy of both (the frame handler's). SX_P0/1: each one's
;; next step (0: quiet); SX_N0/1: the jiffies left of its step.
SFX_ISR: PROC
        PSHR    R5
        CLRR    R3                      ; channel 0 (B), then 1 (C)
@@ch:   MOVR    R3, R1
        ADDI    #const_SX_P0, R1
        MVI@    R1, R4
        TSTR    R4
        BEQ     @@nx
        MOVR    R3, R2
        ADDI    #const_SX_N0, R2
        MVI@    R2, R0
        TSTR    R0
        BEQ     @@step                  ; (just started)
        DECR    R0
        MVO@    R0, R2
        BNEQ    @@nx
@@step: MVI@    R4, R0                  ; the period
        MOVR    R3, R5
        ADDI    #$1F1, R5
        MVO@    R0, R5
        ADDI    #3, R5
        SWAP    R0
        MVO@    R0, R5
        MVI@    R4, R0                  ; how long, how loud
        TSTR    R0
        BNEQ    @@go
        CLRR    R4                      ; the end
@@go:   MVO@    R4, R1
        MOVR    R0, R5                  ; the jiffies
        SLR     R0, 2
        SLR     R0, 2
        MVO@    R0, R2
        ANDI    #15, R5
        MOVR    R3, R1
        ADDI    #$1FC, R1
        MVO@    R5, R1
@@nx:   INCR    R3
        CMPI    #2, R3
        BNEQ    @@ch
        PULR    PC
        ENDP
