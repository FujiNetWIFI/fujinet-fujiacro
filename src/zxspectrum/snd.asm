; snd.asm -- FujiAcro's sounds on the ZX Spectrum: the Atari's
; (src/atari/sound.c), their steps made this machine's by tools/zx/mksfx.py
; (gen/zxspectrum/snd.inc). From FujiNet Golf's src/zxspectrum/sound.asm.
;
; Two slots: 0 the game's sounds (the phases), 1 the talk's, the menus' and
; the clock's. A step is how loud, a tone's period, and how long in
; sixtieths.
;
; With an AY-3-8912 (every 128K, +2, +2A, +3, or a 48K's interface at FFFDh
; and BFFDh: found at start-up by reading a register back) slot 0 is channel
; A, slot 1 channel B: the interrupt writes the chip once a frame. With none
; (a bare 48K) the beeper: the louder slot is a burst every frame, inside the
; interrupt, at its step's pitch and as long as it is loud (at most two
; fifths of the frame), so nothing waits for it.
;
;   void snd_init(void)         silence; is there an AY?
;   void snd_cue(uint8_t id)    sound.h's SND_*
;   void snd_stop(void)         silence
;   snd_frame                   once a frame, from the interrupt (isr.asm)

        SECTION code_user

        PUBLIC  _snd_init, _snd_cue, _snd_stop, snd_frame, _zx_ay, _snd_said
        EXTERN  zx_fifth

        INCLUDE "snd.inc"

        defc    AY_REG = $FFFD
        defc    AY_DATA = $BFFD
        defc    ULA = $FE
        defc    SPEAKER = $10
        defc    SND_DEAL = 3
        defc    SND_OVER = 6

        defc    S_ON = 0                ; a slot: playing,
        defc    S_LEFT = 1              ;  sixtieths left of its step,
        defc    S_NEXT = 2              ;  its next step,
        defc    S_VOICE = 4             ;  how loud it is now, and its period
        defc    S_SIZE = 7

_snd_init:
        xor     a
        ld      (_zx_ay),a
        ld      e,$A5                   ; register 0 reads back what is written, twice?
        call    ay_put
        ld      b,AY_REG / 256
        in      a,(c)
        cp      $A5
        jr      nz,_snd_stop
        xor     a
        ld      e,$5A
        call    ay_put
        ld      b,AY_REG / 256
        in      a,(c)
        cp      $5A
        jr      nz,_snd_stop
        ld      a,7
        out     (c),a
        in      a,(c)
        and     $C0                     ; (the mixer's two port bits stay as they are)
        ld      (ay_ports),a
        ld      a,1
        ld      (_zx_ay),a

_snd_stop:
        xor     a
        ld      (slot_game + S_ON),a
        ld      (slot_game + S_VOICE),a
        ld      (slot_talk + S_ON),a
        ld      (slot_talk + S_VOICE),a
        ret

_snd_cue:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        ld      (_snd_said),a
        ld      de,slot_talk
        cp      SND_DEAL
        jr      c,sc_set
        cp      SND_OVER + 1
        jr      nc,sc_set
        ld      de,slot_game
sc_set: ld      hl,sn_cues
        add     a,a
        ld      c,a
        ld      b,0
        add     hl,bc
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        ex      de,hl
        ld      (hl),0                  ; off: the interrupt leaves it alone meanwhile
        push    hl
        inc     hl
        ld      (hl),0
        inc     hl
        ld      (hl),c
        inc     hl
        ld      (hl),b
        pop     hl
        ld      (hl),1
        ret

snd_frame:
        ld      ix,slot_game
        call    sl_step
        ld      ix,slot_talk
        call    sl_step
        ld      a,(_zx_ay)
        or      a
        jp      z,beep
        ld      hl,slot_game + S_VOICE
        ld      d,0
        call    ay_voice
        ld      hl,slot_talk + S_VOICE
        ld      d,1
        call    ay_voice
        ld      a,(ay_ports)            ; the mixer: tones A and B
        or      $3C
        ld      e,a
        ld      a,7
        ; fall into ay_put

; ay_put: register A = E (keeps A, D, HL)
ay_put: ld      bc,AY_REG
        out     (c),a
        ld      b,AY_DATA / 256
        out     (c),e
        ret

; ay_voice: voice HL on channel D
ay_voice:
        ld      a,d
        add     a,8
        ld      e,(hl)
        call    ay_put
        inc     e
        dec     e
        ret     z
        inc     hl
        ld      e,(hl)
        ld      a,d
        add     a,a
        call    ay_put
        inc     hl
        ld      e,(hl)
        inc     a
        jr      ay_put

; sl_step: slot IX: its step's time, or its next step
sl_step:
        ld      a,(ix+S_ON)
        or      a
        ret     z
        ld      a,(ix+S_LEFT)
        or      a
        jr      z,ss_next
        dec     a
        ld      (ix+S_LEFT),a
        jr      z,ss_next
        dec     a                       ; (the fifth frame's other sixtieth: never a step's last)
        ret     z
        ld      a,(zx_fifth)
        cp      5
        ret     nz
        dec     (ix+S_LEFT)
        ret
ss_next:
        ld      l,(ix+S_NEXT)
        ld      h,(ix+S_NEXT+1)
        ld      a,(hl)
        ld      (ix+S_VOICE),a
        or      a
        jr      nz,ss_take
        ld      (ix+S_ON),a             ; (it is over)
        ret
ss_take:
        ld      c,a
        inc     hl
        ld      a,(hl)
        ld      (ix+S_VOICE+1),a
        inc     hl
        ld      a,(hl)
        and     15
        ld      (ix+S_VOICE+2),a
        ld      a,(hl)
        rrca
        rrca
        rrca
        rrca
        and     15
        ld      (ix+S_LEFT),a
        inc     hl
ss_keep:
        ld      (ix+S_NEXT),l
        ld      (ix+S_NEXT+1),h
        ret

; ---- the beeper ----------------------------------------------------------------

beep:   ld      hl,slot_game + S_VOICE
        ld      a,(slot_talk + S_VOICE)
        cp      (hl)
        jr      c,bp_voice
        ld      hl,slot_talk + S_VOICE
bp_voice:
        ld      a,(hl)
        or      a
        ret     z
        ld      b,a
        ; a tone: half its cycle is period / 2 turns of 32 T-states
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        srl     d
        rr      e
        ld      a,d
        or      e
        jr      nz,bt_long
        inc     e
bt_long:
        ld      h,b                     ; HL: the burst, 64 turns for each step of volume
        ld      l,0
        srl     h
        rr      l
        srl     h
        rr      l
        ld      c,0
bt_half:
        ld      a,c
        xor     SPEAKER
        ld      c,a
        out     (ULA),a
        push    de
bt_turn:
        dec     de
        ld      a,d
        or      e
        nop
        nop
        jp      nz,bt_turn
        pop     de
        or      a
        sbc     hl,de
        jr      nc,bt_half
        ret
        SECTION bss_user
_zx_ay:         defs    1               ; there is an AY
_snd_said:      defs    1               ; the last cue (for the rigs)
ay_ports:       defs    1
slot_game:        defs    S_SIZE
slot_talk:        defs    S_SIZE
