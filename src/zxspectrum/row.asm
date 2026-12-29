; row.asm -- the ZX Spectrum's screen, a row of cells (scr.c).
;
;   void row_show(void)   the cells of row rs_row that differ (rs_want,
;                         rs_shown: words, a letter and its colors) put on the
;                         screen, and in rs_shown

        SECTION code_user

        PUBLIC  _row_show, _rs_want, _rs_shown, _rs_row
        EXTERN  _font

_row_show:
        ld      a,(_rs_row)             ; BC: the row's first cell, its top line
        ld      c,a
        and     $18
        or      $40
        ld      b,a
        ld      a,c
        rrca
        rrca
        rrca
        and     $E0
        ld      c,a
        ld      a,b                     ; and the high byte of its colors
        rrca
        rrca
        rrca
        and     3
        or      $58
        ld      (rs_color + 1),a
        ld      hl,(_rs_want)
        ld      de,(_rs_shown)
rs_1:   ld      a,(de)
        cp      (hl)
        jr      z,rs_2
        ld      a,(hl)
        ld      (de),a
        push    hl
        push    de
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,_font - $20 * 8
        add     hl,de
        ld      d,b
        ld      e,c
        REPT    8
        ld      a,(hl)
        ld      (de),a
        inc     hl
        inc     d
        ENDR
        pop     de
        pop     hl
rs_2:   inc     hl
        inc     de
        ld      a,(de)
        cp      (hl)
        jr      z,rs_3
        ld      a,(hl)
        ld      (de),a
        push    hl
        ld      hl,(rs_color)
        ld      l,c
        ld      (hl),a
        pop     hl
rs_3:   inc     hl
        inc     de
        inc     c
        ld      a,c
        and     31
        jr      nz,rs_1
        ret

        SECTION bss_user
_rs_want:       defs    2
_rs_shown:      defs    2
_rs_row:        defs    1
rs_color:       defs    2
