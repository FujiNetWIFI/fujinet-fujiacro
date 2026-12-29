' ===========================================================================
' isr.bas -- the frame handler (ON FRAME GOSUB frame_isr) and the jiffy
' clock, FujiNet Golf's. IntyBASIC allows one handler: the clock, the
' controllers and the sound hang off it. It can run before the program's
' start-up (every variable is 0 then: ready says when it may do more than
' count), and it must stay short and shallow: the stack is small.
' ===========================================================================

    DIM #jiffy                  ' jiffies since boot: 60 a second (PAL counts every 5th twice)
    UNSIGNED #jiffy
    DIM pal5, ready, isr_t

frame_isr: PROCEDURE
    #jiffy = #jiffy + 1
    isr_t = 1
    IF NTSC = 0 THEN
        pal5 = pal5 + 1
        IF pal5 >= 5 THEN pal5 = 0 : #jiffy = #jiffy + 1 : isr_t = 2
    END IF
    IF ready = 0 THEN RETURN
    CALL READ_INPUT
    CALL SFX_ISR
    IF isr_t = 2 THEN CALL SFX_ISR
END
