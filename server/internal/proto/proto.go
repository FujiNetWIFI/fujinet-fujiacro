// Package proto holds FujiAcro's wire constants (docs/PROTOCOL.md).
// `make proto` writes them out as src/proto.h.
package proto

const (
	Version = 1
	Port    = 9917
	AppKey  = 0x15

	MaxFrame   = 128          // a decoded frame: type, payload, two sums
	MaxPayload = MaxFrame - 3 //
	Window     = 192          // encoded bytes in flight to a client

	RoomLen  = 8
	NameLen  = 8
	Seats    = 10
	NoSeat   = 0xFF
	RoomRec  = 24
	MaxLen   = 64 // the most letters in an answer or a line of chat
	SayLen   = MaxLen + 1
	MaxAcro  = 7
	MinAcro  = 3
	MaxCols  = 80
	MinCols  = 12
	MaxRooms = 8
)

// HELLO
const (
	HVersion = 0
	HFlags   = 1
	HRoom    = 2
	HName    = 10
	HID      = 18 // two bytes the client made up when it started
	HCols    = 20 // the chat's columns
	HHist    = 21 // lines of old chat it wants on joining
	HCaps    = 22
	HPlat    = 23
	HelloLen = 24

	HelloWatch = 1

	CapUpper = 1 // capitals only: the server folds the text
	CapFew   = 2 // no letters but A-Z 0-9 and . : ? + - * / = $ : it folds the rest
)

// platforms, for the logs
const (
	PlatTest = iota
	PlatAtari
	PlatApple2
	PlatCoco
	PlatCoco3
	PlatMsdos
	PlatAdam
	PlatZXSpectrum
	PlatH89
	PlatIntv
	PlatOdyssey2
)

// client -> server
const (
	SCHello  = 'H'
	SCRooms  = 'T'
	SCAct    = 'A'
	SCResync = 'R'
	SCCredit = 'C'
	SCPing   = 'P'
	SCBye    = 'B'
	SCRows   = 'G'

	CreditQuiet = 1
)

// server -> client
const (
	CSPatch  = 'Q'
	CSCommit = 'M'
	CSRoom   = 'T'
	CSError  = 'E'
	CSLine   = 'L'
)

// LINE: num16, style, seat, lead, text
const (
	LNum    = 0
	LStyle  = 2
	LSeat   = 3
	LLead   = 4
	LineHdr = 5

	LineRestart = 0x80 // in the style: the count of rows begins again here
	LineAgain   = 0x40 // an old row, asked for (SCRows): not the next one
)

// a line's style
const (
	StChat   = iota // someone talking: the first `lead` letters are their name
	StSystem        // the game talking to everyone
	StNote          // the game talking to you alone
	StDeal          // a new round's letters
	StEntry         // an entry to vote on: `lead` letters are its number
	StWin           // the round's winner, the game's
	StResult        // an entry with its author and votes
	NStyles
)

const (
	ErrNoRoom  = 1
	ErrVersion = 2
	ErrCaps    = 3
)

const (
	ActSay   = 1 // turn, text...
	ActStart = 2
	ActList  = 3 // the entries again, to me alone
	ActLeave = 4
	ActScore = 5 // everyone's score, to me alone
)

const (
	PhWait   = iota // talk, until someone starts
	PhWrite         // letters are up: answers
	PhVote          // entries are up: votes
	PhResult        // who wrote what
	PhOver          // the game is won
)

// STATE
const (
	OPhase   = 0
	OTurn    = 1 // changes with every phase: what a line was typed in
	OSeat    = 2
	OHost    = 3
	ORound   = 4
	OClock   = 5 // seconds left, 0 no clock
	OGoal    = 6
	ONLet    = 7
	OLetters = 8 // MaxAcro letters
	OIn      = OLetters + MaxAcro
	OEntries = OIn + 1 // entries to vote on
	OMine    = OIn + 2 // 1: your answer is in; voting: the number of your own entry
	OVote    = OIn + 3 // your vote (0: none)
	OVotes   = OIn + 4 // votes in
	OWinner  = OIn + 5 // a seat, once the game is over
	OSeats   = OIn + 6
	SeatRec  = NameLen + 2
	StateLen = OSeats + Seats*SeatRec

	SName  = 0
	SFlags = NameLen
	SScore = NameLen + 1

	SfUsed = 1
	SfConn = 2
	SfBot  = 4
	SfDone = 8 // has answered, or voted
)
