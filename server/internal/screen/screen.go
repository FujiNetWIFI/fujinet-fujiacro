// Package screen lays out the one screen FujiAcro is played on, as every
// client does: letters, clock and scores on top, the chat, a line to type
// on. The terminal client and the mock-ups draw what it makes.
package screen

import (
	"fmt"
	"slices"
	"strings"

	"fujiacro/internal/client"
	"fujiacro/internal/proto"
)

// what a cell is, for its colour
const (
	Text = iota
	Head
	Letter // a letter still to be written
	Lit    // a letter whose word is typed
	Clock
	Late // the clock, nearly out
	Score
	Me
	Name // a name, in its seat's colour
	System
	Note
	Deal
	Number
	Entry
	Win
	Result
	Input
	Hint
)

// Cell is one character of the screen.
type Cell struct {
	Ch   byte
	Role int
	Seat int
}

// Shape is a machine's screen.
type Shape struct {
	Cols, Rows int
	Side       int  // columns of a score panel at the right (0: rows on top)
	Scores     int  // rows of scores on top
	Foot       int  // rows under the typing line the machine keeps (a T9 strip)
	Upper      bool // capitals only
}

// ChatCols and ChatRows are the chat's part.
func (s Shape) ChatCols() int { return s.Cols - s.Side }
func (s Shape) ChatRows() int { return s.Rows - 2 - s.Scores - s.Foot }

// Screen is the rows made.
type Screen [][]Cell

func (s Screen) put(row, col int, role, seat int, text string) int {
	for i := 0; i < len(text) && col < len(s[row]); i++ {
		s[row][col] = Cell{text[i], role, seat}
		col++
	}
	return col
}

// Parked is the back that puts the vote's first entry at the top of the
// chat: a screen too small for the entries and the talk stays there until
// its player has voted, and moves by hand (0: all of them show anyway).
func Parked(sh Shape, lines []client.Line) int {
	for i := len(lines) - 1; i >= 0; i-- {
		if l := lines[i]; l.Style == proto.StEntry && strings.HasPrefix(l.Text, "1.") {
			return max(len(lines)-i-sh.ChatRows(), 0)
		}
	}
	return 0
}

// Matched is how many of the letters the words typed so far answer.
func Matched(letters, typed string) int {
	n := 0
	for _, w := range strings.Fields(strings.ToUpper(typed)) {
		i := strings.IndexFunc(w, func(r rune) bool { return r >= 'A' && r <= 'Z' })
		if i < 0 {
			continue
		}
		if n >= len(letters) || w[i] != letters[n] {
			break
		}
		n++
	}
	return n
}

// Make lays the screen out. back is how many rows the chat is scrolled up.
func Make(sh Shape, c *client.Client, typed string, back int) Screen {
	s := make(Screen, sh.Rows)
	for i := range s {
		s[i] = make([]Cell, sh.Cols)
		for j := range s[i] {
			s[i][j] = Cell{' ', Text, 0}
		}
	}
	for j := range s[0] {
		s[0][j].Role = Head
	}
	s.head(sh, c, typed)
	s.scores(sh, c)

	top, rows := 1+sh.Scores, sh.ChatRows()
	last := max(len(c.Lines)-back, 0)
	first := max(last-rows, 0)
	for i, l := range c.Lines[first:last] {
		s.line(top+rows-(last-first)+i, l)
	}

	if back > 0 { // more below
		s[top+rows-1][sh.Cols-sh.Side-1] = Cell{'+', Me, 0}
	}

	row := sh.Rows - 1 - sh.Foot
	for j := range s[row] {
		s[row][j].Role = Input
	}
	x := s.put(row, 0, Input, 0, ">")
	if typed == "" {
		s.put(row, x, Hint, 0, hint(sh, c))
	} else {
		room := sh.Cols - x - 1
		if len(typed) > room {
			typed = typed[len(typed)-room:]
		}
		x = s.put(row, x, Input, 0, typed)
		s.put(row, x, Input, 0, "_")
	}
	if sh.Upper {
		for i := range s {
			for j := range s[i] {
				s[i][j].Ch = strings.ToUpper(string(s[i][j].Ch))[0]
			}
		}
	}
	return s
}

func (s Screen) head(sh Shape, c *client.Client, typed string) {
	let := c.Letters()
	lit := 0
	if c.Phase() == proto.PhWrite && !strings.HasPrefix(typed, ".") {
		lit = Matched(let, typed)
		if c.State[proto.OMine] != 0 && typed == "" {
			lit = len(let)
		}
	}
	gap := " "
	if sh.Cols < 32 {
		gap = ""
	}
	x := 0
	if sh.Cols >= 32 {
		x = 1
	}
	if let == "" {
		x = s.put(0, x, Head, 0, "FujiAcro")
	}
	for i := range let {
		role := Letter
		if i < lit {
			role = Lit
		}
		x = s.put(0, x, role, 0, string(let[i])+gap)
	}
	secs := int(c.State[proto.OClock])
	clock := ""
	if secs > 0 {
		clock = fmt.Sprintf("%d:%02d", secs/60, secs%60)
	}
	role := Clock
	if secs <= 10 {
		role = Late
	}
	word := map[int]string{proto.PhWait: "Waiting", proto.PhWrite: "Write", proto.PhVote: "Vote", proto.PhResult: "Results", proto.PhOver: "Game over"}[c.Phase()]
	n := 0
	for i := range proto.Seats {
		if c.Player(i).Flags&proto.SfConn != 0 {
			n++
		}
	}
	in := ""
	switch c.Phase() {
	case proto.PhWrite:
		in = fmt.Sprintf("%d of %d in", c.State[proto.OIn], n)
	case proto.PhVote:
		in = fmt.Sprintf("%d of %d voted", c.State[proto.OVotes], n)
	}
	s.put(0, sh.Cols-len(clock)-x0(sh), role, 0, clock)
	switch {
	case sh.Cols >= 80:
		s.put(0, 18, Head, 0, fmt.Sprintf("Round %-3d %-10s %-14s First to %d", c.State[proto.ORound], word, in, c.State[proto.OGoal]))
	case sh.Cols >= 40:
		s.put(0, 17, Head, 0, fmt.Sprintf("%-7s%s", word, strings.Replace(in, " of ", "/", 1)))
	case sh.Cols >= 32:
		s.put(0, 17, Head, 0, word)
	case sh.Cols >= 20: // (a gap after our name; and the last word must miss the clock)
		x := 8
		if let == "" {
			x = 10
		}
		if c.Phase() == proto.PhOver {
			word = "Over"
		}
		s.put(0, x, Head, 0, word)
	}
}

func x0(sh Shape) int {
	if sh.Cols >= 32 {
		return 1
	}
	return 0
}

func (s Screen) scores(sh Shape, c *client.Client) {
	var by []int
	for i := range proto.Seats {
		if c.Player(i).Flags&proto.SfUsed != 0 {
			by = append(by, i)
		}
	}
	score := func(i int) int { return int(c.Player(i).Score) }
	slices.SortStableFunc(by, func(a, b int) int { return score(b) - score(a) })
	role := func(i int) int {
		if i == c.Seat() {
			return Me
		}
		return Score
	}
	if sh.Side > 0 {
		x := sh.ChatCols()
		for r := 1; r < sh.Rows-1; r++ {
			s.put(r, x, Head, 0, "\xb3")
		}
		s.put(1, x+2, Head, 0, "Scores")
		for r, i := range by {
			p, mark := c.Player(i), " "
			if p.Flags&proto.SfDone != 0 {
				mark = "*"
			}
			s.put(3+r, x+2, Name, i, mark+p.Name)
			s.put(3+r, x+13, role(i), 0, fmt.Sprintf("%3d", p.Score))
		}
		return
	}
	// flow them over the rows there are, the best first, but always you
	row, x := 1, x0(sh)
	for k, i := range by {
		p := c.Player(i)
		t := fmt.Sprintf("%s %d", p.Name, p.Score)
		if x+len(t) > sh.Cols {
			row, x = row+1, x0(sh)
		}
		if row > sh.Scores {
			return
		}
		if me := slices.Index(by, c.Seat()); me > k && row == sh.Scores { // keep room for you
			q := c.Player(c.Seat())
			if mine := fmt.Sprintf("%s %d", q.Name, q.Score); x+len(t)+2+len(mine) > sh.Cols {
				x = s.put(row, x, Name, c.Seat(), q.Name)
				s.put(row, x, Me, 0, fmt.Sprintf(" %d", q.Score))
				return
			}
		}
		x = s.put(row, x, Name, i, p.Name)
		x = s.put(row, x, role(i), 0, fmt.Sprintf(" %d", p.Score)) + 2
	}
}

func (s Screen) line(row int, l client.Line) {
	lead, body := Name, Text
	switch l.Style {
	case proto.StSystem:
		body = System
	case proto.StNote:
		body = Note
	case proto.StDeal:
		body = Deal
	case proto.StEntry:
		lead, body = Number, Entry
	case proto.StWin:
		body = Win
	case proto.StResult:
		body = Result
	}
	n := int(l.Lead)
	x := s.put(row, 0, lead, int(l.Seat), l.Text[:n])
	s.put(row, x, body, 0, l.Text[n:])
}

func hint(sh Shape, c *client.Client) string {
	long, short, tiny := "Chat, or /start to begin a game", "Chat, or /start", "CHAT"
	switch c.Phase() {
	case proto.PhWrite:
		long, short, tiny = "Your phrase for these letters (. first to chat)", "Your phrase (. to chat)", "YOUR PHRASE"
	case proto.PhVote:
		long, short, tiny = "A number votes, anything else is chat", "Number votes, words chat", "VOTE OR CHAT"
	case proto.PhResult:
		long, short, tiny = "Chat until the next letters", "Chat", "CHAT"
	}
	switch {
	case sh.Cols >= 60:
		return long
	case sh.Cols >= 32:
		return short
	}
	return tiny
}
