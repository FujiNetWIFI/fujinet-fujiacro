// Package game is FujiAcro's rules: one room's seats, letters, entries,
// votes, scores and talk. It keeps no time of its own: Tick is told how
// many milliseconds have gone by. It knows nothing of screens; what it
// says goes into the Log, which package server wraps for each client.
package game

import (
	"fmt"
	"math/rand/v2"
	"slices"
	"strconv"
	"strings"

	"fujiacro/internal/bot"
	"fujiacro/internal/proto"
)

// Settings are the host's to change ("/write 90").
type Settings struct {
	Write, Vote, Talk int // seconds
	Goal              int
	Bots              int // bots fill the room up to this many players; 0 none
}

func Defaults() Settings { return Settings{Write: 60, Vote: 40, Talk: 15, Goal: 30, Bots: 4} }

const (
	MinPlayers = 3
	hurry      = 5000  // ms left once everyone is done
	overFor    = 30000 // ms the winner stays up
	logKeep    = 200
	burst      = 4     // lines of chat at once...
	holdFor    = 30000 // ms a game waits for the only player it had
	refill     = 1500  // ...and one more every this many ms
)

// Item is one thing said in the room.
type Item struct {
	N     int // its place in the log, from 1
	To    int // a seat, or -1 for everyone
	Style int
	Seat  int    // who it is about, or NoSeat
	Lead  string // the name or number in front
	Text  string
}

// Seat is a player.
type Seat struct {
	Used, Conn, Bot bool
	Name            string
	Score           int
	entry           string // this round's answer
	votedFor        int    // a seat, -1 none
	due             int    // a bot: ms until it answers or votes
	talk            int    // ms of chat saved up
	warned          bool
}

// Game is one room.
type Game struct {
	Set     Settings
	Phase   int
	Turn    byte
	Round   int
	Letters string
	Clock   int // ms left; 0 with no clock
	Winner  int
	Seats   [proto.Seats]Seat
	Log     []Item
	said    int
	was     int   // the phase before this one
	order   []int // entry number-1 -> seat
	def     Settings
	alone   int // ms the game still waits for its last player to come back
	rng     *rand.Rand
}

func New(seed uint64, set Settings) *Game {
	return &Game{Set: set, def: set, Winner: proto.NoSeat, rng: rand.New(rand.NewPCG(seed, 0xAC20))}
}

func (g *Game) say(to, style, seat int, lead, text string) {
	g.said++
	g.Log = append(g.Log, Item{N: g.said, To: to, Style: style, Seat: seat, Lead: lead, Text: text})
	if len(g.Log) > logKeep {
		g.Log = slices.Delete(g.Log, 0, len(g.Log)-logKeep)
	}
}
func (g *Game) all(f string, a ...any) {
	g.say(-1, proto.StSystem, proto.NoSeat, "", fmt.Sprintf(f, a...))
}
func (g *Game) note(seat int, f string, a ...any) {
	g.say(seat, proto.StNote, proto.NoSeat, "", fmt.Sprintf(f, a...))
}

// Said is the number of the last thing said.
func (g *Game) Said() int { return g.said }

func (g *Game) count(f func(*Seat) bool) (n int) {
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && f(s) {
			n++
		}
	}
	return
}

// Humans is how many people are here now.
func (g *Game) Humans() int  { return g.count(func(s *Seat) bool { return s.Conn && !s.Bot }) }
func (g *Game) present() int { return g.count(func(s *Seat) bool { return s.Conn }) }

// Host is the first person here (NoSeat: nobody).
func (g *Game) Host() int {
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && s.Conn && !s.Bot {
			return i
		}
	}
	return proto.NoSeat
}

func (g *Game) find(name string) int {
	for i := range g.Seats {
		if g.Seats[i].Used && g.Seats[i].Name == name {
			return i
		}
	}
	return -1
}

// Join seats name. Someone who dropped out gets their seat and score back;
// a name in use gets a number; -1: the room is full.
func (g *Game) Join(name string) int {
	if i := g.find(name); i >= 0 {
		s := &g.Seats[i]
		if !s.Conn && !s.Bot {
			s.Conn = true
			g.all("%s is back.", name)
			return i
		}
		base := name
		for n := 2; g.find(name) >= 0; n++ {
			d := strconv.Itoa(n)
			name = base[:min(len(base), proto.NameLen-len(d))] + d
		}
	}
	i := g.free()
	if i < 0 {
		return -1
	}
	g.Seats[i] = Seat{Used: true, Conn: true, Name: name, votedFor: -1, talk: burst * refill}
	g.all("%s is here.", name)
	return i
}

// Welcome tells someone who has just sat down where things stand.
func (g *Game) Welcome(seat int) {
	switch g.Phase {
	case proto.PhWait:
		g.note(seat, "/start begins a game, /help tells more.")
	case proto.PhWrite:
		g.note(seat, "Write a phrase for %s!", spaced(g.Letters))
	case proto.PhVote:
		g.note(seat, "Type a number to vote:")
		g.list(seat)
	}
}

// free finds a seat: an empty one, a bot's, or one left by someone gone.
func (g *Game) free() int {
	for _, ok := range []func(*Seat) bool{
		func(s *Seat) bool { return !s.Used },
		func(s *Seat) bool { return s.Bot },
		func(s *Seat) bool { return !s.Conn },
	} {
		for i := range g.Seats {
			// a seat with an entry on the board stays until the round is over
			if s := &g.Seats[i]; ok(s) && !(s.Used && s.entry != "") {
				g.vacate(i)
				return i
			}
		}
	}
	return -1
}

// vacate empties a seat; votes for whoever was in it go too.
func (g *Game) vacate(i int) {
	for j := range g.Seats {
		if g.Seats[j].votedFor == i {
			g.Seats[j].votedFor = -1
		}
	}
	g.Seats[i] = Seat{votedFor: -1}
}

// Drop: a player's link is gone. The seat waits for them until the game ends.
func (g *Game) Drop(i int) {
	if i < 0 || !g.Seats[i].Used || !g.Seats[i].Conn {
		return
	}
	g.Seats[i].Conn = false
	g.all("%s has gone.", g.Seats[i].Name)
	if g.Humans() == 0 {
		g.reset()
	}
}

// Lose: a player's link was cut. As Drop, but a game nobody is left in
// stands still a while: they may be dialing again.
func (g *Game) Lose(i int) {
	if i < 0 || !g.Seats[i].Used || !g.Seats[i].Conn {
		return
	}
	if g.Humans() > 1 || g.Phase == proto.PhWait {
		g.Drop(i)
		return
	}
	g.Seats[i].Conn = false
	g.all("%s has gone.", g.Seats[i].Name)
	g.alone = holdFor
}

// reset: nobody is left; the next to come finds a fresh room.
func (g *Game) reset() {
	g.alone = 0
	for i := range g.Seats {
		g.Seats[i] = Seat{votedFor: -1}
	}
	g.Set, g.Log, g.order, g.Letters = g.def, nil, nil, ""
	g.Round, g.Winner = 0, proto.NoSeat
	g.phase(proto.PhWait, 0)
}

func (g *Game) phase(p, ms int) {
	g.was, g.Phase, g.Clock = g.Phase, p, ms
	if g.Turn++; g.Turn == 0 {
		g.Turn = 1
	}
}

// bots brings the room up to Set.Bots players.
func (g *Game) bots() {
	if g.Set.Bots == 0 {
		for i := range g.Seats {
			if g.Seats[i].Bot {
				g.vacate(i)
			}
		}
	}
	for g.present() < g.Set.Bots {
		i := g.free()
		if i < 0 {
			return
		}
		name := ""
		for _, k := range g.rng.Perm(len(bot.Names)) {
			if g.find(bot.Names[k]) < 0 {
				name = bot.Names[k]
				break
			}
		}
		if name == "" {
			return
		}
		g.Seats[i] = Seat{Used: true, Conn: true, Bot: true, Name: name, votedFor: -1}
		g.all("%s (a bot) sits down.", name)
	}
}

// Start begins a game: any player may.
func (g *Game) Start(seat int) {
	if seat < 0 {
		return
	}
	if g.Phase != proto.PhWait && g.Phase != proto.PhOver {
		g.note(seat, "The game is on already.")
		return
	}
	g.bots()
	if n := g.present(); n < MinPlayers {
		g.note(seat, "It takes %d to play, and there are %d. /bots 4 brings in bots.", MinPlayers, n)
		return
	}
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && !s.Conn {
			g.vacate(i)
		}
		g.Seats[i].Score = 0
	}
	g.Round, g.Winner = 0, proto.NoSeat
	g.all("%s starts the game. First to %d wins!", g.Seats[seat].Name, g.Set.Goal)
	g.deal()
}

// how often a letter comes up: about as often as words begin with it, the
// hardest ones rare
var weights = [26]int{9, 8, 9, 7, 5, 7, 6, 7, 5, 3, 3, 7, 8, 5, 5, 8, 1, 7, 12, 11, 3, 3, 8, 0, 2, 1}

// Deal makes n letters: never the same one three times.
func Deal(rng *rand.Rand, n int) string {
	total := 0
	for _, w := range weights {
		total += w
	}
	var b []byte
	for len(b) < n {
		k := rng.IntN(total)
		c := 0
		for k >= weights[c] {
			k -= weights[c]
			c++
		}
		ch := byte('A' + c)
		if strings.Count(string(b), string(ch)) < 2 {
			b = append(b, ch)
		}
	}
	return string(b)
}

func spaced(s string) string { return strings.Join(strings.Split(s, ""), " ") }

func (g *Game) deal() {
	for i := range g.Seats {
		g.Seats[i].entry, g.Seats[i].votedFor = "", -1
	}
	g.bots()
	if g.present() < MinPlayers {
		g.all("Not enough players to go on: the game is off.")
		g.wait()
		return
	}
	for i := range g.Seats {
		s := &g.Seats[i]
		s.due = g.Set.Write*150 + g.rng.IntN(g.Set.Write*600)
	}
	n := len(g.Letters)
	for n == len(g.Letters) { // never the same length twice running
		n = proto.MinAcro + g.rng.IntN(proto.MaxAcro-proto.MinAcro+1)
	}
	g.order = nil
	g.Round++
	g.Letters = Deal(g.rng, n)
	g.say(-1, proto.StDeal, proto.NoSeat, "", fmt.Sprintf("Round %d: %s", g.Round, spaced(g.Letters)))
	g.phase(proto.PhWrite, g.Set.Write*1000)
}

func (g *Game) wait() {
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && (s.Bot || !s.Conn) {
			g.vacate(i)
		}
		g.Seats[i].entry, g.Seats[i].votedFor = "", -1
	}
	g.Letters, g.order = "", nil
	g.phase(proto.PhWait, 0)
}

// Tick moves the clock on.
func (g *Game) Tick(ms int) {
	if g.alone > 0 {
		if g.Humans() > 0 {
			g.alone = 0
		} else if g.alone -= ms; g.alone <= 0 {
			g.reset()
		}
		return
	}
	for i := range g.Seats {
		s := &g.Seats[i]
		if s.talk = min(s.talk+ms, burst*refill); s.talk >= burst*refill/2 {
			s.warned = false
		}
		if s.Bot && s.due > 0 && (g.Phase == proto.PhWrite || g.Phase == proto.PhVote) {
			if s.due -= ms; s.due <= 0 {
				g.botActs(i)
			}
		}
	}
	if g.Clock == 0 {
		return
	}
	if g.Clock -= ms; g.Clock > 0 {
		return
	}
	g.Clock = 0
	switch g.Phase {
	case proto.PhWrite:
		g.vote()
	case proto.PhVote:
		g.result()
	case proto.PhResult:
		g.deal()
	case proto.PhOver:
		g.all("/start for another game.")
		g.wait()
	}
}

func (g *Game) botActs(i int) {
	s := &g.Seats[i]
	if g.Phase == proto.PhWrite {
		for range 5 {
			if text := bot.Write(g.rng, g.Letters); len(text) <= proto.MaxLen && !g.taken(text, i) {
				s.entry = text
				break
			}
		}
	} else if n := len(g.order); n > 0 {
		if k := g.order[g.rng.IntN(n)]; k != i {
			s.votedFor = k
		} else if n > 1 {
			s.votedFor = g.order[(slices.Index(g.order, i)+1+g.rng.IntN(n-1))%n]
		}
	}
	g.hurry()
}

// hurry cuts the clock short once everyone has done their part.
func (g *Game) hurry() {
	if g.count(func(s *Seat) bool { return s.Conn && !g.done(s) }) == 0 {
		g.Clock = min(g.Clock, hurry)
	}
}

func (g *Game) done(s *Seat) bool {
	switch g.Phase {
	case proto.PhWrite:
		return s.entry != ""
	case proto.PhVote:
		return s.votedFor >= 0
	}
	return false
}

func (g *Game) taken(text string, but int) bool {
	for i := range g.Seats {
		if i != but && strings.EqualFold(g.Seats[i].entry, text) {
			return true
		}
	}
	return false
}

func (g *Game) vote() {
	for i := range g.Seats {
		if g.Seats[i].entry != "" {
			g.order = append(g.order, i)
		}
	}
	g.rng.Shuffle(len(g.order), func(a, b int) { g.order[a], g.order[b] = g.order[b], g.order[a] })
	switch len(g.order) {
	case 0:
		g.all("Time! Nobody wrote anything.")
		g.phase(proto.PhResult, g.Set.Talk*1000)
		return
	case 1:
		i := g.order[0]
		g.all("Time! Only one entry, so there is no vote:")
		g.say(-1, proto.StResult, i, g.Seats[i].Name, g.Seats[i].entry)
		g.phase(proto.PhResult, g.Set.Talk*1000)
		return
	}
	g.all("Time! Type a number to vote:")
	g.list(-1)
	for i := range g.Seats {
		g.Seats[i].due = g.Set.Vote*150 + g.rng.IntN(g.Set.Vote*500)
	}
	g.phase(proto.PhVote, g.Set.Vote*1000)
}

func (g *Game) list(to int) {
	for n, i := range g.order {
		g.say(to, proto.StEntry, proto.NoSeat, strconv.Itoa(n+1), g.Seats[i].entry)
	}
}

// Scores tells seat everyone's score, the best first.
func (g *Game) Scores(seat int) {
	if seat >= 0 && g.pay(seat) {
		g.scores(seat)
	}
}

func (g *Game) scores(seat int) {
	var by []int
	for i := range g.Seats {
		if g.Seats[i].Used {
			by = append(by, i)
		}
	}
	slices.SortStableFunc(by, func(a, b int) int { return g.Seats[b].Score - g.Seats[a].Score })
	var all []string
	for _, i := range by {
		all = append(all, fmt.Sprintf("%s %d", g.Seats[i].Name, g.Seats[i].Score))
	}
	g.note(seat, "Scores: %s. First to %d.", strings.Join(all, ", "), g.Set.Goal)
}

// List shows seat the entries again.
func (g *Game) List(seat int) {
	if seat >= 0 && g.Phase == proto.PhVote && g.pay(seat) {
		g.list(seat)
	}
}

func (g *Game) result() {
	votes := map[int]int{}
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && s.votedFor >= 0 {
			votes[s.votedFor]++
		}
	}
	by := slices.Clone(g.order)
	slices.SortStableFunc(by, func(a, b int) int { return votes[b] - votes[a] })
	top := votes[by[0]]
	g.all("The votes are in:")
	for _, i := range by {
		g.say(-1, proto.StResult, i, fmt.Sprintf("+%d %s", votes[i], g.Seats[i].Name), g.Seats[i].entry)
	}
	if top == 0 {
		g.all("Nobody voted, so nobody scores.")
	}
	for _, i := range by {
		s := &g.Seats[i]
		if top == 0 || votes[i] != top {
			break
		}
		if s.votedFor < 0 {
			g.say(-1, proto.StWin, i, s.Name, "didn't vote, and scores nothing!")
			continue
		}
		pts := top + len(g.Letters)
		s.Score = min(s.Score+pts, 255)
		g.say(-1, proto.StWin, i, s.Name, fmt.Sprintf("wins %d points!", pts))
	}
	best, at, tie := -1, 0, false
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && s.Score >= best {
			tie = s.Score == best
			best, at = s.Score, i
		}
	}
	switch {
	case best >= g.Set.Goal && tie:
		g.all("A tie at %d! One more round.", best)
	case best >= g.Set.Goal:
		g.Winner = at
		g.say(-1, proto.StWin, at, g.Seats[at].Name, fmt.Sprintf("WINS THE GAME with %d points!", best))
		g.phase(proto.PhOver, overFor)
		return
	}
	g.phase(proto.PhResult, g.Set.Talk*1000)
}

// pay takes a line's worth of a seat's patience.
func (g *Game) pay(seat int) bool {
	s := &g.Seats[seat]
	if s.talk < refill {
		if !s.warned {
			s.warned = true
			g.note(seat, "Slow down a little.")
		}
		return false
	}
	s.talk -= refill
	return true
}

// Clean makes text fit to pass on: printable ASCII, single spaces, MaxLen.
func Clean(text string) string {
	b := make([]byte, 0, len(text))
	for i := 0; i < len(text); i++ {
		if c := text[i]; c >= ' ' && c < 0x7F {
			b = append(b, c)
		} else {
			b = append(b, ' ')
		}
	}
	return strings.Join(strings.Fields(string(b)), " ")
}

// Fits says what is wrong with an answer to letters ("": nothing). A word
// counts by its first letter; what holds no letter at all is no word.
func Fits(letters, text string) string {
	var first []byte
	for _, w := range strings.Fields(strings.ToUpper(text)) {
		if i := strings.IndexFunc(w, func(r rune) bool { return r >= 'A' && r <= 'Z' }); i >= 0 {
			first = append(first, w[i])
		}
	}
	for i := 0; i < len(first) && i < len(letters); i++ {
		if first[i] != letters[i] {
			return fmt.Sprintf("Word %d needs %s %c.", i+1, article(letters[i]), letters[i])
		}
	}
	if len(first) != len(letters) {
		return fmt.Sprintf("%s takes %d words, not %d.", letters, len(letters), len(first))
	}
	return ""
}

func article(c byte) string {
	if strings.IndexByte("AEFHILMNORSX", c) >= 0 {
		return "an"
	}
	return "a"
}

// Say is a line typed by seat while the turn was turn: a command, an
// answer, a vote or chat, by the phase. A line meant for a phase that has
// just ended is never let out as chat.
func (g *Game) Say(seat int, turn byte, text string) {
	if seat < 0 {
		return
	}
	text = Clean(text)
	if text == "" {
		g.List(seat)
		return
	}
	s := &g.Seats[seat]
	if text[0] == '/' {
		if g.pay(seat) {
			g.command(seat, text[1:])
		}
		return
	}
	dot := text[0] == '.'
	n, err := strconv.Atoi(text)
	number := err == nil
	stale := turn != g.Turn
	if stale && !dot && (g.was == proto.PhWrite || g.was == proto.PhVote && number) {
		g.note(seat, "Too late, that round is over.")
		return
	}
	switch {
	case dot:
		text = strings.TrimSpace(text[1:])
	case stale: // typed as talk between rounds: talk it is
	case g.Phase == proto.PhWrite:
		g.answer(seat, text)
		return
	case g.Phase == proto.PhVote && number:
		g.voteFor(seat, n)
		return
	}
	if text == "" || !g.pay(seat) {
		return
	}
	if len(text) > proto.MaxLen {
		text = text[:proto.MaxLen]
	}
	g.say(-1, proto.StChat, seat, s.Name, text)
}

func (g *Game) answer(seat int, text string) {
	s := &g.Seats[seat]
	switch why := Fits(g.Letters, text); {
	case len(text) > proto.MaxLen:
		g.note(seat, "Too long: %d letters at most.", proto.MaxLen)
	case why != "":
		g.note(seat, "%s To chat, put . first.", why)
	case g.taken(text, seat):
		g.note(seat, "Someone wrote just that. Try another.")
	default:
		s.entry = text
		g.note(seat, "You're in: %s", text)
		g.hurry()
	}
}

func (g *Game) voteFor(seat, n int) {
	switch {
	case n < 1 || n > len(g.order):
		g.note(seat, "Vote 1 to %d.", len(g.order))
	case g.order[n-1] == seat:
		g.note(seat, "That one is yours. Vote for another.")
	default:
		g.Seats[seat].votedFor = g.order[n-1]
		g.note(seat, "You voted for %d.", n)
		g.hurry()
	}
}

func (g *Game) command(seat int, text string) {
	f := strings.Fields(strings.ToLower(text))
	if len(f) == 0 {
		return
	}
	set := map[string]struct {
		p      *int
		lo, hi int
		what   string
	}{
		"write": {&g.Set.Write, 20, 180, "seconds to write"},
		"vote":  {&g.Set.Vote, 15, 120, "seconds to vote"},
		"talk":  {&g.Set.Talk, 5, 60, "seconds between rounds"},
		"goal":  {&g.Set.Goal, 10, 100, "points to win"},
		"bots":  {&g.Set.Bots, 0, proto.Seats, "players, with bots"},
	}
	switch f[0] {
	case "start":
		g.Start(seat)
		return
	case "scores":
		g.scores(seat)
		return
	case "help":
		g.note(seat, "/start begins, /scores shows the scores. While writing, . in front of a line makes it chat.")
		g.note(seat, "Host: /write /vote /talk (seconds), /goal (points), /bots (0: none).")
		return
	}
	v, ok := set[f[0]]
	if !ok {
		g.note(seat, "No such command. /help lists them.")
		return
	}
	if len(f) < 2 {
		g.note(seat, "%d %s.", *v.p, v.what)
		return
	}
	n, err := strconv.Atoi(f[1])
	switch {
	case seat != g.Host():
		g.note(seat, "Only the host can change that.")
	case err != nil || n < v.lo || n > v.hi:
		g.note(seat, "/%s takes %d to %d.", f[0], v.lo, v.hi)
	default:
		*v.p = n
		if f[0] == "bots" && n == 0 {
			g.all("No bots, from the next round.")
		} else {
			g.all("Now %d %s.", n, v.what)
		}
	}
}

// State is what the client in seat (-1: watching) is shown.
func (g *Game) State(seat int) []byte {
	b := make([]byte, proto.StateLen)
	b[proto.OPhase], b[proto.OTurn] = byte(g.Phase), g.Turn
	b[proto.OSeat], b[proto.OHost] = byte(seat), byte(g.Host())
	b[proto.ORound], b[proto.OClock] = byte(g.Round), byte((g.Clock+999)/1000)
	b[proto.OGoal], b[proto.ONLet] = byte(g.Set.Goal), byte(len(g.Letters))
	copy(b[proto.OLetters:], g.Letters)
	b[proto.OIn] = byte(g.count(func(s *Seat) bool { return s.entry != "" }))
	if g.Phase == proto.PhVote {
		b[proto.OEntries] = byte(len(g.order))
	}
	b[proto.OVotes] = byte(g.count(func(s *Seat) bool { return s.votedFor >= 0 }))
	b[proto.OWinner] = byte(g.Winner)
	if seat >= 0 {
		s := &g.Seats[seat]
		if s.votedFor >= 0 {
			b[proto.OVote] = byte(slices.Index(g.order, s.votedFor) + 1)
		}
		if g.Phase == proto.PhWrite && s.entry != "" {
			b[proto.OMine] = 1
		} else if g.Phase == proto.PhVote {
			b[proto.OMine] = byte(slices.Index(g.order, seat) + 1)
		}
	}
	for i := range g.Seats {
		s, r := &g.Seats[i], b[proto.OSeats+i*proto.SeatRec:]
		if !s.Used {
			continue
		}
		copy(r[:proto.NameLen], s.Name)
		f := proto.SfUsed
		if s.Conn {
			f |= proto.SfConn
		}
		if s.Bot {
			f |= proto.SfBot
		}
		if g.done(s) {
			f |= proto.SfDone
		}
		r[proto.SFlags], r[proto.SScore] = byte(f), byte(s.Score)
	}
	return b
}

// VotedFor is the seat that seat has voted for, -1 none.
func (g *Game) VotedFor(seat int) int { return g.Seats[seat].votedFor }
