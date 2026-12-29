' ===========================================================================
' sound.bas -- the PSG (sound.h's cues, made for it by tools/intv/mksfx.py;
' the engine is sfx.asm, a jiffy at a time from the frame handler).
' ===========================================================================

    CONST SND_TICK   = 0        ' a menu's bar moves
    CONST SND_TALK   = 1        ' a row of chat
    CONST SND_NOTE   = 2        ' the game says something to you alone
    CONST SND_DEAL   = 3        ' the phases
    CONST SND_VOTE   = 4
    CONST SND_RESULT = 5
    CONST SND_OVER   = 6
    CONST SND_CLOCK  = 7        ' a second of the last ten

    DIM sid, snd_off

' snd_cue: cue sid.
snd_cue: PROCEDURE
    IF snd_off = 0 THEN CALL SFX_CUE(sid)
END

snd_toggle_mute: PROCEDURE
    snd_off = 1 - snd_off
    CALL SFX_STOP
    sid = SND_NOTE : GOSUB snd_cue
END
