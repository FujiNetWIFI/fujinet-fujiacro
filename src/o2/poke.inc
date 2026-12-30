; poke.inc -- the way into the fixed half, a copy in each page that writes it.

; poke_slot: aim POKE at the row in slot A (0-29). Clobbers A, r0-r2.
poke_slot:
    mov r2,#5
ps_l:
    add a,#256-10
    jnc ps_k
    inc r2
    jmp ps_l
ps_k:
    add a,#10
    rl a
    mov r1,a
    rl a
    rl a
    rl a
    add a,r1

; poke_at: aim POKE at the fixed half's address r2:A (r2 = $4-$7). Leaves the
; register file selecting POKE, so each poke_b after it is one MOVX (inline:
; `mov r0,#FN_W_REGDATA` once, then `movx @r0,a` a byte) -- until a farcall.
; Clobbers A, r0, r1.
poke_at:
    mov r1,a
    mov r0,#FN_W_REGSEL
    mov a,#FN_REG_POKE_LO
    movx @r0,a
    inc r0
    mov a,r1
    movx @r0,a
    dec r0
    mov a,#FN_REG_POKE_HI
    movx @r0,a
    inc r0
    mov a,r2
    add a,#0FCh                 ; - 4: offset from $400
    movx @r0,a
    dec r0
    mov a,#FN_REG_POKE
    movx @r0,a
    ret

; poke_b: store A at the POKE pointer and advance it. Clobbers r0.
poke_b:
    mov r0,#FN_W_REGDATA
    movx @r0,a
    ret
