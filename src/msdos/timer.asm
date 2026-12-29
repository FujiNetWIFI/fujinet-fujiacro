;
; timer.asm -- the PIT's interrupt (INT 8, set by plat.c), 60 a second: it
; counts the jiffy, and every 65536 of the PIT's counts goes on to the
; BIOS's (the time of day, the floppy's motor). Short, and with the 8259
; told at once, so the UART's interrupt can cut in: at 115200 bps a byte
; comes every 87 us. 8086 only.
;
; timer_setup: once, before INT 8 is pointed here.
;
        .8086

DGROUP  GROUP   _DATA, _BSS
_DATA   SEGMENT WORD PUBLIC 'DATA'
_DATA   ENDS
_BSS    SEGMENT WORD PUBLIC 'BSS'
_BSS    ENDS

        EXTRN   _frame_count:WORD, _bios_acc:WORD, _old_int8:DWORD

PIT_TICK EQU    19886                   ; 1193182 / 60 (plat.c's)

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:NOTHING

old8    DD      0                       ; the BIOS's INT 8

        PUBLIC  timer_setup_
timer_setup_ PROC NEAR
        push    ax
        mov     ax, word ptr _old_int8
        mov     word ptr cs:old8, ax
        mov     ax, word ptr _old_int8 + 2
        mov     word ptr cs:old8 + 2, ax
        pop     ax
        ret
timer_setup_ ENDP

        PUBLIC  timer_isr_
timer_isr_ PROC FAR
        push    ax
        push    ds
        mov     ax, DGROUP
        mov     ds, ax
        inc     _frame_count
        add     _bios_acc, PIT_TICK
        jc      t_bios
        mov     al, 20h
        out     20h, al
        pop     ds
        pop     ax
        iret
t_bios: pop     ds
        pop     ax
        jmp     dword ptr cs:old8       ; (its EOI and IRET)
timer_isr_ ENDP

_TEXT   ENDS
        END
