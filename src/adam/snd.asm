; snd.asm -- FujiAcro's sounds on the Adam's SN76489A (port FFh): the
; Atari's (src/atari/sound.c), their steps made this chip's by
; tools/adam/mksfx.py (gen/adam/snd.inc). (FujiNet Golf's src/sn76489.)
;
; Two slots, each with a tone channel: 0 the game's sounds (the phases), 1
; the talk's, the menus' and the clock's. A step is how loud, a period and
; how long in sixtieths; $FF ends a sound.
;
;   snd_cue     A the sound (sound.h's SND_*)
;   snd_stop    silence
;   snd_frame   once a frame, from the frame interrupt (tms.asm)

        SECTION code_user

        PUBLIC  snd_frame, _snd_init, _snd_stop, snd_cue
        EXTERN  _nmi_pal

        defc    SN = $FF
        defc    SND_DEAL = 3
        defc    SND_OVER = 6
        defc    S_ON = 0                ; a slot: playing,
        defc    S_LEFT = 1              ;  sixtieths left of its step,
        defc    S_PTR = 2               ;  its next step

_snd_init:
_snd_stop:
        xor     a
        ld      (sn_s0+S_ON),a
        ld      (sn_s1+S_ON),a
        ld      a,$9F                   ; the three tones and the noise: off
        call    sn_out
        ld      a,$BF
        call    sn_out
        ld      a,$DF
        call    sn_out
        ld      a,$FF
        ; fall into sn_out

; sn_out: A to the chip (which wants 32 of its clocks a write)
sn_out: out     (SN),a
        ex      (sp),hl
        ex      (sp),hl
        ret

snd_cue:
        ld      de,sn_s1
        cp      SND_DEAL
        jr      c,sc_set
        cp      SND_OVER+1
        jr      nc,sc_set
        ld      de,sn_s0
sc_set: ld      hl,sn_cues
        add     a,a
        add     a,l
        ld      l,a
        jr      nc,sc_1
        inc     h
sc_1:   ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        xor     a
        ld      (de),a                  ; off: the interrupt leaves it alone meanwhile
        inc     de
        ld      (de),a
        inc     de
        ld      a,l
        ld      (de),a
        inc     de
        ld      a,h
        ld      (de),a
        dec     de
        dec     de
        dec     de
        ld      a,1
        ld      (de),a
        ret

; a frame (a 50 Hz machine: every fifth frame is two sixtieths)
snd_frame:
        ld      a,(_nmi_pal)
        or      a
        jr      z,sf_tick
        ld      hl,sn_five
        ld      a,(hl)
        or      a
        jr      nz,sf_p
        ld      a,5
sf_p:   dec     a
        ld      (hl),a
        call    z,sf_tick
sf_tick:
        ld      ix,sn_s0
        ld      c,0
        call    sf_slot
        ld      ix,sn_s1
        ld      c,1
        ; fall into sf_slot

; sf_slot: slot C (IX its state): its step's time, or its next step
sf_slot:
        ld      a,(ix+S_ON)
        or      a
        ret     z
        ld      a,(ix+S_LEFT)
        or      a
        jr      z,sf_next
        dec     a
        ld      (ix+S_LEFT),a
        ret     nz
sf_next:
        ld      l,(ix+S_PTR)
        ld      h,(ix+S_PTR+1)
        ld      a,(hl)
        cp      $FF
        jr      z,sf_end
        ld      b,a                     ; B: how loud
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; DE: the period
        inc     hl
        ld      a,(hl)
        ld      (ix+S_LEFT),a
        inc     hl
        ld      (ix+S_PTR),l
        ld      (ix+S_PTR+1),h
        call    sf_chan                 ; A: this slot's channel ($80, $A0)
        push    af
        call    sf_per
        pop     af
        or      $10
        ld      l,a
        ld      a,b
        and     $0F
        or      l
        jp      sn_out
sf_end: ld      (ix+S_ON),0
        call    sf_chan
        or      $1F
        jp      sn_out

; sf_chan: slot C's tone channel, as the chip names it: $80, $A0
sf_chan:
        ld      a,c
        rrca
        rrca
        rrca
        or      $80
        ret

; sf_per: channel A ($80, $A0): its period DE (10 bits)
sf_per: ld      l,a
        ld      a,e
        and     $0F
        or      l
        call    sn_out
        ld      a,e
        rrca
        rrca
        rrca
        rrca
        and     $0F
        ld      l,a
        ld      a,d
        rlca
        rlca
        rlca
        rlca
        and     $30
        or      l
        jp      sn_out

        INCLUDE "snd.inc"               ; (gen/adam: the sounds)

; void snd_cue(uint8_t id), its argument in this variable
        PUBLIC  _sn_go, _sn_id
_sn_go: ld      a,(_sn_id)
        jp      snd_cue

        SECTION bss_user
_sn_id: defs    1
sn_s0:  defs    4                       ; the game's slot
sn_s1:  defs    4                       ; the others'
sn_five: defs   1
