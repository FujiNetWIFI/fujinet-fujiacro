; hd_send: the top line's character r3: cell r4, colour<<1 r5. The vblank
; writes it (fixed.inc). Clobbers A, r1.
hd_send:
    mov a,r4
    add a,#(256-Y0/4)&0FFh
    clr c
    rlc a
    mov r1,#HPTR
    mov @r1,a
    clr a
    addc a,r5
    inc r1
    mov @r1,a
    mov a,r3
    rl a
    rl a
    add a,#vdc_char0+2
    mov r1,#HREG
    mov @r1,a
    ret
