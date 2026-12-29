; tms.asm -- the Coleco Adam's TMS9918A: Graphics II, every cell its own
; eight pattern bytes and eight color bytes (the name table counts 0-255
; three times and is never written again), so any cell is any letter in any
; two colors. The frame interrupt, and a row of the screen put there.
; (FujiNet Golf's src/tms9918.)
;
; The VDP's interrupt is the Z80's NMI and cannot be masked. It must read
; the VDP's status to be let go, and that read also resets the address
; latch: between the two bytes of an address, or inside a run of data, it
; would send what follows to the wrong place. So whoever is at the VDP holds
; it (vlock ... vfree); the NMI then leaves the status alone and says so in
; vdp_pend, the VDP keeps its line down (no second NMI comes), and vfree
; takes the frame.
;
; Timing: while the display is on, the VDP needs 8 microseconds (29
; T-states) after a byte through the data port before it is touched again.
; No emulator checks it; tools/adamsim/adamrun does.

        defc    VDP_DATA = $BE
        defc    VDP_CTRL = $BF
        defc    VR_NT    = $1800        ; names (the patterns are at 0)
        defc    VR_SAT   = $1B00        ; sprite attributes: none
        defc    VR_CT    = $2000        ; colors, as the patterns

        SECTION code_user

        PUBLIC  _z80_nmi, _vdp_catch_up, _tms_init, _tms_on, _tms_quiet, _row_show
        PUBLIC  _vdp_busy, _vdp_pend, _vbi_count, _frame_count, _nmi_pal
        PUBLIC  _rs_want, _rs_shown, _rs_row
        EXTERN  snd_frame, _font

; ---- the lock ----
; (both keep every register)
vlock:  push    af
        ld      a,1
        ld      (_vdp_busy),a
        pop     af
        ret

vfree:  push    af
        xor     a
        ld      (_vdp_busy),a
        ld      a,(_vdp_pend)
        or      a
        call    nz,_vdp_catch_up
        pop     af
        ret

; ---- the frame interrupt ----
_z80_nmi:
        push    af
        ld      a,(_vdp_busy)
        or      a
        jr      nz,nmi_busy
        in      a,(VDP_CTRL)    ; the status: lets the interrupt go
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        call    nmi_frame
        pop     iy
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        retn
nmi_busy:
        ld      a,1
        ld      (_vdp_pend),a
        pop     af
        retn

; void vdp_catch_up(void): the frame the NMI left for us (keeps all but AF)
_vdp_catch_up:
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        ld      a,1
        ld      (_vdp_busy),a   ; (the frame's work must not be cut by another)
cu_again:
        xor     a
        ld      (_vdp_pend),a
        in      a,(VDP_CTRL)
        bit     7,a             ; (the NMI may have got there first)
        call    nz,nmi_frame
        ld      a,(_vdp_pend)
        or      a
        jr      nz,cu_again
        ld      (_vdp_busy),a
        pop     iy
        pop     ix
        pop     hl
        pop     de
        pop     bc
        ret

; a frame: the display's count, the sixtieths (a 50 Hz machine counts every
; fifth frame twice), the sound
nmi_frame:
        ld      hl,_vbi_count
        inc     (hl)
        ld      hl,(_frame_count)
        inc     hl
        ld      a,(_nmi_pal)
        or      a
        jr      z,nf_count
        ld      a,(nmi_five)
        or      a
        jr      nz,nf_have
        ld      a,5
nf_have:
        dec     a
        jr      nz,nf_five
        inc     hl              ; the fifth: one more
nf_five:
        ld      (nmi_five),a
nf_count:
        ld      (_frame_count),hl
        jp      snd_frame

; ---- the VRAM ----
; (all of these are called with the lock held)

; vwr: the address HL, to write
vwr:    ld      a,l
        out     (VDP_CTRL),a
        ld      a,h
        or      $40
        out     (VDP_CTRL),a
        ret

; vfill: BC bytes of A from HL (51 T-states a byte)
vfill:  ld      d,a
        call    vwr
vf_1:   ld      a,d
        out     (VDP_DATA),a
        dec     bc
        ld      a,b
        or      c
        jr      nz,vf_1
        ret

; void row_show(void): the cells of row rs_row that differ (rs_want,
; rs_shown: words, a letter and its color byte) put on the screen, and in
; rs_shown. C is the cell's place in its row (8 bytes a cell), and the low
; byte of its address in both tables; the row is the high one.
_row_show:
        ld      hl,(_rs_want)
        ld      de,(_rs_shown)
        ld      c,0
        call    vlock
rs_1:   ld      a,(de)
        cp      (hl)
        jr      z,rs_3
        ld      a,(hl)
        ld      (de),a
        push    hl
        push    de
        ld      l,a
        ld      a,c
        out     (VDP_CTRL),a
        ld      a,(_rs_row)
        or      $40
        out     (VDP_CTRL),a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,_font-$20*8
        add     hl,de
        ld      b,8
rs_2:   ld      a,(hl)
        out     (VDP_DATA),a
        inc     hl
        djnz    rs_2                    ; (37 T-states a byte)
        pop     de
        pop     hl
rs_3:   inc     hl
        inc     de
        ld      a,(de)
        cp      (hl)
        jr      z,rs_5
        ld      a,c
        out     (VDP_CTRL),a
        ld      a,(_rs_row)
        or      $40+VR_CT/256
        out     (VDP_CTRL),a
        ld      a,(hl)
        ld      (de),a
        ld      b,8
rs_4:   out     (VDP_DATA),a
        nop
        nop
        djnz    rs_4                    ; (32 T-states a byte)
rs_5:   inc     hl
        inc     de
        ld      a,c
        add     a,8
        ld      c,a
        jr      nc,rs_1
        jp      vfree

; tms_reg: register C = A (the lock held)
tms_reg:
        out     (VDP_CTRL),a
        ld      a,c
        or      $80
        out     (VDP_CTRL),a
        ret

; ---- set-up ----
; tms_init: Graphics II, the screen off and empty, the interrupt on
_tms_init:
tms_init:
        call    vlock
        ld      hl,ti_regs
        ld      c,0
ti_1:   ld      a,(hl)
        call    tms_reg
        inc     hl
        inc     c
        ld      a,c
        cp      8
        jr      nz,ti_1
        ld      hl,0            ; everything 0
        ld      bc,$4000
        xor     a
        call    vfill
        ld      hl,VR_NT        ; the names: 0-255, three times
        call    vwr
        ld      b,3
        xor     a
ti_2:   out     (VDP_DATA),a
        nop
        inc     a
        jr      nz,ti_2
        djnz    ti_2
        ld      hl,VR_SAT       ; no sprites
        call    vwr
        ld      a,$D0
        out     (VDP_DATA),a
        jp      vfree

ti_regs:
        defb    $02             ; R0: Graphics II
        defb    $A2             ; R1: 16K, off, the interrupt on
        defb    VR_NT/$400      ; R2: the names
        defb    $FF             ; R3: the colors at $2000, all of them
        defb    $03             ; R4: the patterns at $0000, all of them
        defb    VR_SAT/$80      ; R5
        defb    $07             ; R6
        defb    $01             ; R7: the border, black

; void tms_on(void): the picture shown
_tms_on:
        ld      a,$E2
to_1:   call    vlock
        ld      c,1
        call    tms_reg
        jp      vfree

; void tms_quiet(void): the screen and its interrupt off, for good
_tms_quiet:
        ld      a,1
        ld      (_vdp_busy),a
        ld      a,$80
        ld      c,1
        jp      tms_reg

        SECTION bss_user
_vdp_busy:      defs    1
_vdp_pend:      defs    1
_vbi_count:     defs    1       ; display frames
_frame_count:   defs    2       ; sixtieths
_nmi_pal:       defs    1       ; a 50 Hz machine
nmi_five:       defs    1
_rs_want:       defs    2
_rs_shown:      defs    2
_rs_row:        defs    1
