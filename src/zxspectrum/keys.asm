; keys.asm -- the ZX Spectrum's keyboard, its eight half-rows.
;
;   uint8_t kb_read(void)   them into kb_raw (FEFE first; a bit set for a key
;                           down); 0: no key is down

        SECTION code_user

        PUBLIC  _kb_read, _kb_raw

_kb_read:
        ld      hl,_kb_raw
        ld      bc,$FEFE
        ld      d,0
kr_1:   in      a,(c)
        cpl
        and     $1F
        ld      (hl),a
        or      d
        ld      d,a
        inc     hl
        rlc     b
        jr      c,kr_1
        ld      l,d
        ret

        SECTION bss_user
_kb_raw:        defs    8
