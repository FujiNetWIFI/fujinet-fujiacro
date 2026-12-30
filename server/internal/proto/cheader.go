package proto

import (
	"fmt"
	"io"
)

// CHeader writes the wire constants as C #defines: src/proto.h.
func CHeader(w io.Writer) {
	fmt.Fprintln(w, "/* FujiAcro wire constants. Made by `make proto` from")
	fmt.Fprintln(w, "   server/internal/proto: do not edit. See docs/PROTOCOL.md. */")
	fmt.Fprintln(w, "#ifndef PROTO_H\n#define PROTO_H")
	group := func(title string, kv ...any) {
		fmt.Fprintf(w, "\n/* %s */\n", title)
		for i := 0; i < len(kv); i += 2 {
			fmt.Fprintf(w, "#define %-15s %d\n", kv[i], kv[i+1])
		}
	}
	group("sizes", "PROTO_VERSION", Version, "MAX_FRAME", MaxFrame, "MAX_PAYLOAD", MaxPayload, "WINDOW", Window,
		"ACRO_PORT", Port, "ACRO_APPKEY", AppKey, "ROOM_LEN", RoomLen, "NAME_LEN", NameLen, "SEATS", Seats,
		"NO_SEAT", NoSeat, "ROOM_REC", RoomRec, "MAX_ROOMS", MaxRooms, "MAX_LEN", MaxLen, "SAY_LEN", SayLen, "MAX_ACRO", MaxAcro)
	group("HELLO", "H_VERSION", HVersion, "H_FLAGS", HFlags, "H_ROOM", HRoom, "H_NAME", HName, "H_ID", HID,
		"H_COLS", HCols, "H_HIST", HHist, "H_CAPS", HCaps, "H_PLAT", HPlat, "HELLO_LEN", HelloLen,
		"HELLO_WATCH", HelloWatch, "CAP_UPPER", CapUpper, "CAP_FEW", CapFew)
	group("platforms", "PLAT_TEST", PlatTest, "PLAT_ATARI", PlatAtari, "PLAT_APPLE2", PlatApple2, "PLAT_COCO", PlatCoco,
		"PLAT_COCO3", PlatCoco3, "PLAT_MSDOS", PlatMsdos, "PLAT_ADAM", PlatAdam, "PLAT_ZXSPECTRUM", PlatZXSpectrum,
		"PLAT_H89", PlatH89, "PLAT_INTV", PlatIntv, "PLAT_ODYSSEY2", PlatOdyssey2)
	group("client -> server", "SC_HELLO", SCHello, "SC_ROOMS", SCRooms, "SC_ACT", SCAct, "SC_RESYNC", SCResync,
		"SC_CREDIT", SCCredit, "SC_PING", SCPing, "SC_BYE", SCBye, "SC_ROWS", SCRows, "CREDIT_QUIET", CreditQuiet)
	group("server -> client", "CS_PATCH", CSPatch, "CS_COMMIT", CSCommit, "CS_ROOM", CSRoom, "CS_ERROR", CSError, "CS_LINE", CSLine)
	group("LINE", "L_NUM", LNum, "L_STYLE", LStyle, "L_SEAT", LSeat, "L_LEAD", LLead, "LINE_HDR", LineHdr, "LINE_RESTART", LineRestart, "LINE_AGAIN", LineAgain,
		"ST_CHAT", StChat, "ST_SYSTEM", StSystem, "ST_NOTE", StNote, "ST_DEAL", StDeal, "ST_ENTRY", StEntry, "ST_WIN", StWin,
		"ST_RESULT", StResult, "N_STYLES", NStyles)
	group("errors", "ERR_NO_ROOM", ErrNoRoom, "ERR_VERSION", ErrVersion, "ERR_CAPS", ErrCaps)
	group("actions", "ACT_SAY", ActSay, "ACT_START", ActStart, "ACT_LIST", ActList, "ACT_LEAVE", ActLeave, "ACT_SCORE", ActScore)
	group("phases", "PH_WAIT", PhWait, "PH_WRITE", PhWrite, "PH_VOTE", PhVote, "PH_RESULT", PhResult, "PH_OVER", PhOver)
	group("STATE", "O_PHASE", OPhase, "O_TURN", OTurn, "O_SEAT", OSeat, "O_HOST", OHost, "O_ROUND", ORound, "O_CLOCK", OClock,
		"O_GOAL", OGoal, "O_NLET", ONLet, "O_LETTERS", OLetters, "O_IN", OIn, "O_ENTRIES", OEntries, "O_MINE", OMine,
		"O_VOTE", OVote, "O_VOTES", OVotes, "O_WINNER", OWinner, "O_SEATS", OSeats, "SEAT_REC", SeatRec, "STATE_LEN", StateLen,
		"S_NAME", SName, "S_FLAGS", SFlags, "S_SCORE", SScore, "SF_USED", SfUsed, "SF_CONN", SfConn, "SF_BOT", SfBot, "SF_DONE", SfDone)
	fmt.Fprintln(w, "\n#endif")
}
