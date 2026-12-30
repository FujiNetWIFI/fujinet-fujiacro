; ram.inc -- where everything lives: 192 bytes in the console, and the
; cartridge's fixed half (fixed.inc: rows, FBUF), which the main program
; POKEs and reads back with MOVP through a getter in the same page.
;
; Internal RAM (64 bytes):
;   $00-$07  register bank 0: the main program
;   $08-$17  the stack, 8 levels: the interrupts take 2 (tools/o2/checkstack.py)
;   $18-$1F  register bank 1: the interrupts' own (fixed.inc)
;   $20-$3C  below
;   $3D-$3F  the BIOS's
FRAMES  equ 020h                ; vblanks
QUIET   equ 021h                ; frames whose last line has been set down
LNO     equ 022h                ; the interrupts': the next line
SLOTS   equ 023h                ; which slot each of the seven lines shows
SNDCNT  equ 02Ah                ; the sound: frames left
HREG    equ 02Bh                ; a single for the vblank to write: its
HPTR    equ 02Ch                ; register (0: none), pointer, control
HCTL    equ 02Dh
CURSX   equ 02Eh                ; the cursor's X, its attribute;
CURSA   equ 02Fh
MOREX   equ 030h                ; the arrow's X (there is more below)
DLEFT   equ 031h                ; the reply's bytes not decoded yet,
DPOS    equ 032h                ; ...where the next one is
DBLK    equ 033h                ; the COBS block's data bytes to come
DFIRST  equ 034h                ; a zero stands before the next block: 1
DN      equ 035h                ; bytes of the frame so far
DS1     equ 036h                ; its sums
DS2     equ 037h
DL1     equ 038h                ; the last two bytes: the sums sent
DL2     equ 039h
DCNT    equ 03Ah                ; bytes left of this step
FRDY    equ 03Bh                ; 1: a whole frame is in FBUF, DN bytes
LIT     equ 03Ch                ; letters answered by what is typed

; External RAM (128 bytes)
TXB     equ 000h                ; the action as it is sent: SC_ACT, its
TXACT   equ 002h                ; number, ACT_*; and for a line said
TXTURN  equ 003h                ; the turn its first letter was typed in,
TYPED   equ 004h                ; its letters
TYPEMAX equ 61
SB      equ TYPED+TYPEMAX       ; 5: a short frame being sent;
SUMS    equ SB+5                ; 2: any frame's sums
TLEN    equ SUMS+2              ; letters typed
; of the STATE, what we need (chat.inc: stmap)
ST_PHASE equ TLEN+1
ST_TURN equ ST_PHASE+1
ST_SEAT equ ST_PHASE+2
ST_CLOCK equ ST_PHASE+3
ST_NLET equ ST_PHASE+4
ST_LET  equ ST_PHASE+5          ; MAX_ACRO
ST_MINE equ ST_LET+MAX_ACRO
ST_VOTE equ ST_MINE+1
SH_PHASE equ ST_VOTE+1          ; what we have shown of it
SH_TURN equ SH_PHASE+1
SH_CLOCK equ SH_PHASE+2
; the link (net.inc; N_INIT zeroes NLINK to AAGE)
NLINK   equ SH_CLOCK+1          ; NL_*
NEVT    equ NLINK+1             ; 1: the link is lost; 2 on: NEVT-1 is ERR_*
NKIND   equ NLINK+2             ; the transaction out (NK_*)
NWAIT   equ NLINK+3             ; ...frames it has been out
NSEQ    equ NLINK+4             ; ...its sequence number
NSTAT   equ NLINK+5             ; frames to the next half second; bit 7: a
                                ; STATUS is due
NTOLD   equ NLINK+6             ; frames since a byte came, or a credit went
NQUIET  equ NLINK+7             ; half seconds since a frame came
NOWED   equ NLINK+8             ; bytes taken and not told
NFLAG   equ NLINK+9             ; NF_*: frames due
TAKEN   equ NLINK+10            ; bytes taken, mod 256
ASEQ    equ NLINK+11            ; the last action's number,
ASTAT   equ NLINK+12            ; ...0 answered, 1 to send, 2 sent
AAGE    equ NLINK+13            ; ...frames ago
; the chat (chat.inc): rows by their number's low byte
NEXTL   equ AAGE+1              ; the next row the server will send
NEXTH   equ NEXTL+1
LO      equ NEXTL+2             ; the oldest row kept,
HI      equ NEXTL+3             ; ...past the newest one kept
TOP     equ NEXTL+4             ; the row at the top of the screen
HOLD    equ NEXTL+5             ; a vote's first entry
SLOT0   equ NEXTL+6             ; LO's slot
UPN     equ NEXTL+7             ; rows still to scroll up,
DNN     equ NEXTL+8             ; ...down
REQT    equ NEXTL+9             ; frames to wait for old rows asked for
; keys and the stick
KLAST   equ REQT+1              ; BIOS readkey's memory
KEY     equ KLAST+1             ; the key pressed this frame
JOY     equ KLAST+2             ; the stick now, J_*
JOYEV   equ KLAST+3             ; ...pressed since, or repeating
REP     equ KLAST+4
OLDPG   equ REP+1               ; farcall's caller's page
CURPG   equ REP+2               ; the page mapped at $800
SNDQ    equ REP+3               ; a cue to sound; its next step
PFX     equ REP+4               ; 1: the multiply key waits for its key
LEAVING equ REP+5               ; frames CLR waits to be pressed again; 80h +
                                ; a key pressed while a line is on its way
FLG     equ REP+6               ; FL_*
HK      equ REP+7               ; the header's next character
TMP0    equ REP+8
TRIES   equ REP+9               ; dials left, after a cut
RAMEND  equ TRIES+1
    if RAMEND<>80h
    error "ram.inc: external RAM does not end at 128"
    endif
; in the menus
RCOUNT  equ HOLD                ; rooms the server has,
RGOT    equ UPN                 ; ...that have come,
RCUR    equ DNN                 ; ...the one picked
MWAIT   equ REQT

FL_PARK equ 01h                 ; the chat stays at HOLD
FL_DEAF equ 02h                 ; rows count again from the next LINE_RESTART
FL_MUTE equ 04h
FL_PLOST equ 08h                ; a patch was lost: no commit until a whole one
FL_STATE equ 10h                ; the STATE is new
FL_LINE equ 20h                 ; the typing line is to be drawn
FL_FRESH equ 40h                ; no STATE yet
FL_CUT  equ 80h                 ; the link was cut: dial until it is back
NL_UP    equ 1
NL_HEARD equ 2
NF_HELLO equ 01h
NF_ROOMS equ 02h
NF_LOST equ 04h                 ; R
NF_UP   equ 08h                 ; G, the rows before LO
NF_DOWN equ 10h                 ; ...from HI on
NF_PING equ 20h
NF_CRED equ 40h                 ; a quiet credit
NF_BYE  equ 80h
NK_READ   equ 1
NK_STATUS equ 2
NK_WRITE  equ 3
