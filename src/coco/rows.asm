*
* rows.asm -- the CoCo's screen: rows moved, and the CoCo 1/2's letters.
*
        section code

        export  _row_up
        ifndef  COCO3
        export  _row_paint
        import  _font
        endc

* void row_up(uint8_t *to, uint8_t *from, uint16_t n16): n16 times 16
* bytes, from the lowest up
_row_up pshs    u,y
        ldu     6,s
        ldx     8,s
        ldy     10,s
@l      ldd     ,x
        std     ,u
        ldd     2,x
        std     2,u
        ldd     4,x
        std     4,u
        ldd     6,x
        std     6,u
        ldd     8,x
        std     8,u
        ldd     10,x
        std     10,u
        ldd     12,x
        std     12,u
        ldd     14,x
        std     14,u
        leax    16,x
        leau    16,u
        leay    -1,y
        bne     @l
        puls    u,y,pc

        ifndef  COCO3
* void row_paint(uint8_t *want, uint8_t *shown, uint8_t *at, uint8_t n): n
* cells of a row, those that are not shown already. A cell is ASCII, +$80
* reversed; at is its top line on the PMODE 4 screen, 32 bytes a line.
_row_paint
        pshs    u,y
        ldx     6,s
        ldu     8,s
        ldy     10,s
        leay    128,y           ; (so its eight lines are in reach)
@next   lda     ,x+
        cmpa    ,u+
        beq     @same
        sta     -1,u
        pshs    x,u
        ldb     #$FF            ; (black on white)
        tsta
        bpl     @norm
        clrb
        anda    #$7F
@norm   pshs    b
        suba    #32
        ldb     #8
        mul
        addd    #_font
        tfr     d,u
        lda     ,u+
        eora    ,s
        sta     -128,y
        lda     ,u+
        eora    ,s
        sta     -96,y
        lda     ,u+
        eora    ,s
        sta     -64,y
        lda     ,u+
        eora    ,s
        sta     -32,y
        lda     ,u+
        eora    ,s
        sta     ,y
        lda     ,u+
        eora    ,s
        sta     32,y
        lda     ,u+
        eora    ,s
        sta     64,y
        lda     ,u+
        eora    ,s
        sta     96,y
        leas    1,s
        puls    x,u
@same   leay    1,y
        dec     13,s
        bne     @next
        puls    u,y,pc
        endc

        endsect
