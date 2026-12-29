;
; scra.asm -- the text screen's cells (scr.c). Small model, near; DS = SS =
; DGROUP. 8086 only.
;
        .8086

DGROUP  GROUP   _DATA, _BSS
_DATA   SEGMENT WORD PUBLIC 'DATA'
_DATA   ENDS
_BSS    SEGMENT WORD PUBLIC 'BSS'
        PUBLIC  _scr_seg, _scr_snow
_scr_seg  DW    ?
_scr_snow DB    ?
_BSS    ENDS

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:DGROUP

; row_show(SI want, BX shown, DI the screen's offset, CX cells): the cells
; that differ go to the screen and to shown. On a CGA the CPU and the beam
; fight over the memory and the screen snows: there a cell waits for the end
; of a line (one is 63 us), or goes at once in the vertical retrace.
        PUBLIC  row_show_
row_show_ PROC NEAR
        mov     es, _scr_seg
        cld
        cmp     _scr_snow, 0
        jne     s_next
r_next: lodsw
        cmp     ax, [bx]
        je      r_same
        mov     [bx], ax
        stosw
        add     bx, 2
        loop    r_next
        ret
r_same: add     bx, 2
        add     di, 2
        loop    r_next
        ret

s_next: lodsw
        cmp     ax, [bx]
        je      s_same
        mov     [bx], ax
        push    bx
        mov     bx, ax
        mov     dx, 3DAh
s_on:   in      al, dx                  ; in a line ...
        test    al, 8                   ; (the vertical retrace: any time)
        jnz     s_put
        test    al, 1
        jnz     s_on
s_off:  in      al, dx                  ; ... until its end
        test    al, 1
        jz      s_off
s_put:  mov     ax, bx
        stosw
        pop     bx
        add     bx, 2
        loop    s_next
        ret
s_same: add     bx, 2
        add     di, 2
        loop    s_next
        ret
row_show_ ENDP

_TEXT   ENDS
        END
