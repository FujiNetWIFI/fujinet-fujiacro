; equ.inc -- constants: the console, the cartridge, the screen.

; ---- P1 (all active low but COPY and LUM) ----
; Main code runs with external RAM and the cart on the bus; the interrupts
; switch to the VDC and put P1 back. COPY low always, or the cart's write
; strobe is gated off. Pages are picked through the mailbox (CODEBANK).
P1_MAIN equ 0AFh                ; XRAM + cart selected, VDC parked
P1_VDC  equ 0B7h                ; VDC selected
P1_JOY  equ 0BBh                ; keyboard scanner (joystick) selected

; ---- the mailbox (fuji_mailbox.h, protocol 2) ----
FN_W_REGSEL     equ 0E0h
FN_W_REGDATA    equ 0E1h
FN_W_DATA       equ 0E2h
FN_W_SEQ        equ 0E3h
FN_REG_DEVICE   equ 000h
FN_REG_CMD      equ 001h
FN_REG_NPARAM   equ 002h
FN_REG_DATA_RST equ 005h
FN_REG_CODEBANK equ 008h
FN_REG_POKE_LO  equ 00Ah
FN_REG_POKE_HI  equ 00Bh
FN_REG_POKE     equ 00Ch
FN_R_ACKSEQ     equ 0F20h
FN_R_ERR        equ 0F22h
FN_R_REPLY_CMD  equ 0F23h
FN_R_RXLEN_LO   equ 0F24h
FN_R_DATA       equ 0F30h       ; the read window: 208 bytes
O2_APP_HDR      equ 0F30h
O2_APP_VERSION  equ 1

; ---- the FujiNet's devices and commands ----
FUJI_DEVICEID   equ 070h
NET_DEVICEID    equ 071h
FC_ACK          equ 006h
FC_AKOPEN       equ 0DCh
FC_AKREAD       equ 0DDh
FC_AKWRITE      equ 0DEh
NC_OPEN         equ 04Fh
NC_CLOSE        equ 043h
NC_READ         equ 052h
NC_WRITE        equ 057h
NC_STATUS       equ 053h
NM_RW           equ 00Ch

; ---- the screen (fixed.inc) ----
; ROWS lines of 16 characters: the four quads, set down again in the 18
; blanked lines under each. A line at Y covers Y..Y+13; Y is a multiple of 4.
ROWS    equ 7
COLS    equ 16
PITCH   equ 32
Y0      equ 16
X0      equ 16
LEAD    equ 1                   ; lines a band starts before its line ends
CTL_ON  equ vdc_ctrl_fore
CELL_SP equ 4*GL_SP
GL_SP   equ 12                  ; the glyph of a space
PAL_LATE equ 1
SPR_OFF equ 0F8h                ; an X or Y out of sight

; the chip's colours, of characters and sprites alike
C_RED    equ 1
C_GREEN  equ 2
C_YELLOW equ 3
C_BLUE   equ 4
C_VIOLET equ 5
C_CYAN   equ 6
C_WHITE  equ 7

; ---- the rows in the cartridge's RAM: ten a page, $5-$7 ----
; 16 cells (4 x the glyph), the two colours, how many pairs of cells have
; the first.
ROWLEN  equ 18
R_COL   equ 16
R_PAIRS equ 17
NCHAT   equ 27                  ; slots 0-26: the chat, round and round
CHATVIS equ 5                   ; ...of them on the screen
S_BLANK equ 27
S_LINE  equ 28                  ; the line typed on
S_MISC  equ 29                  ; no row: ROOM, MYNAME, MYID
LINEAT  equ 8*ROWLEN            ; their places in page $7
MISCAT  equ 9*ROWLEN
ROOM    equ MISCAT              ; as HELLO has them, one after the other
MYNAME  equ ROOM+ROOM_LEN
MYID    equ MYNAME+NAME_LEN
; the menus have the chat's rows: an appkey on its way back in page $5, text
; lines in page $6 (slots 10-16), the rooms' ids in page $7 (slots 20-24)
S_TEXT  equ 10
S_ROOMS equ 20
KEYLEN  equ 64
MENUMAX equ 5                   ; rooms listed

; ---- pages, and their entries (farcall) ----
PG_BOOT equ 0
PG_NET  equ 1
PG_CHAT equ 2
PG_CTL  equ 3
PG_PLAY equ 4
PG_MENU equ 5
PG_SND  equ 6
N_STEP  equ 0
N_INIT  equ 1
V_RESET equ 0
V_STEP  equ 1
V_APPLY equ 2
V_BOTTOM equ 3
V_LOOK  equ 4
K_LOAD  equ 0
C_OPEN  equ 1
C_CLOSE equ 2
K_ROOM  equ 3
K_NAME  equ 4
K_EMPTY equ 5
M_PLAY  equ 0                   ; (GOTO)
U_START equ 0                   ; the menus' ways in (GOTO)
U_LOST  equ 1
U_ERROR equ 2
U_LEAVE equ 3
S_STEP  equ 0

; ---- sounds (tools/o2/mksnd.py): SNDQ is one of these ----
SND_TICK  equ 1
SND_TALK  equ 2
SND_NOTE  equ 3
SND_DEAL  equ 4                 ; writing, voting, results, over: in the
SND_VOTE  equ 5                 ; phases' order
SND_RESULT equ 6
SND_OVER  equ 7
SND_CLOCK equ 8

; ---- keys (the BIOS's codes) ----
K_NONE  equ 0FFh
K_HELD  equ 0C0h
KC_X    equ 29h                 ; the multiply key
KC_CLR  equ 2Eh
KC_ENT  equ 2Fh
J_UP    equ 01h
J_DOWN  equ 02h
J_LEFT  equ 04h
J_RIGHT equ 08h
J_FIRE  equ 10h
J_HELD  equ 80h                 ; a key is held
