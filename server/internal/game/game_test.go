package game

import (
	"fmt"
	"math/rand/v2"
	"strings"
	"testing"

	"fujiacro/internal/bot"
	"fujiacro/internal/proto"
)

// table seats n people in a room without bots and starts.
func table(t *testing.T, n int) *Game {
	t.Helper()
	set := Defaults()
	set.Bots = 0
	g := New(1, set)
	for i := range n {
		if g.Join(fmt.Sprintf("P%d", i)) != i {
			t.Fatal("seat")
		}
	}
	g.Start(0)
	if g.Phase != proto.PhWrite {
		t.Fatal("not dealt")
	}
	return g
}

func (g *Game) last() Item { return g.Log[len(g.Log)-1] }

func answer(g *Game, seat int, word string) string {
	var w []string
	for _, c := range g.Letters {
		w = append(w, string(c)+word)
	}
	s := strings.Join(w, " ")
	g.Say(seat, g.Turn, s)
	return s
}
func number(g *Game, seat int) string {
	for n, i := range g.order {
		if i == seat {
			return fmt.Sprint(n + 1)
		}
	}
	return "?"
}

func TestScoring(t *testing.T) {
	g := table(t, 5)
	n := len(g.Letters)
	answer(g, 0, "a")
	answer(g, 1, "b")
	answer(g, 2, "c")
	g.Tick(60000)
	if g.Phase != proto.PhVote {
		t.Fatal("no vote")
	}
	g.Say(0, g.Turn, number(g, 0)) // its own: refused
	if g.Seats[0].votedFor != -1 {
		t.Fatal("voted for itself")
	}
	g.Say(0, g.Turn, number(g, 1))
	g.Say(1, g.Turn, number(g, 0))
	g.Say(2, g.Turn, number(g, 1))
	g.Say(3, g.Turn, number(g, 1)) // no entry of its own, may vote
	g.Say(3, g.Turn, number(g, 0)) // ...and change its mind: 2-2
	g.Tick(40000)
	if a, b := g.Seats[0].Score, g.Seats[1].Score; a != 2+n || b != 2+n || g.Seats[2].Score != 0 {
		t.Fatal("a tie scores for both:", a, b)
	}
}

func TestWinnerWhoDidNotVote(t *testing.T) {
	g := table(t, 3)
	answer(g, 0, "a")
	answer(g, 1, "b")
	g.Tick(60000)
	g.Say(1, g.Turn, number(g, 0))
	g.Say(2, g.Turn, number(g, 0))
	g.Tick(40000)
	for i, s := range g.Seats {
		if s.Score != 0 {
			t.Fatal(i, "scored")
		}
	}
}

func TestGoalAndTie(t *testing.T) {
	g := table(t, 4)
	win := func(seats ...int) {
		for _, s := range seats {
			answer(g, s, "x")
			answer(g, s, "x"+fmt.Sprint(s))
		}
		g.Tick(60000)
		for i := range 4 {
			g.Say(i, g.Turn, number(g, seats[(i+1)%len(seats)]))
			g.Say(i, g.Turn, number(g, seats[i%len(seats)]))
		}
		g.Tick(40000)
	}
	g.Seats[0].Score, g.Seats[1].Score = 28, 28
	win(0, 1)
	if g.Phase != proto.PhResult || g.Seats[0].Score != g.Seats[1].Score || g.Seats[0].Score < 30 {
		t.Fatal("a tie at the top plays on", g.Phase, g.Seats[0].Score, g.Seats[1].Score)
	}
	g.Seats[0].Score++
	g.Tick(15000)
	g.Tick(60000) // nobody writes
	g.Tick(15000)
	answer(g, 2, "y")
	answer(g, 3, "z")
	g.Tick(60000)
	g.Tick(40000)
	if g.Phase != proto.PhOver || g.Winner != 0 {
		t.Fatal("not won", g.Phase, g.Winner)
	}
	g.Tick(30000)
	if g.Phase != proto.PhWait {
		t.Fatal("not back to waiting")
	}
}

func TestSay(t *testing.T) {
	g := table(t, 3)
	n := len(g.Log)
	g.Say(0, g.Turn, "this is surely no answer at all my friends goodbye")
	if it := g.last(); it.To != 0 || it.Style != proto.StNote {
		t.Fatal("a wrong answer got out", it)
	}
	g.Say(0, g.Turn, ". hello  there\x01")
	if it := g.last(); it.To != -1 || it.Text != "hello there" || it.Lead != "P0" || len(g.Log) != n+2 {
		t.Fatal(it)
	}
	a := answer(g, 1, "q")
	if g.last().To != 1 {
		t.Fatal("an answer got out")
	}
	g.Say(2, g.Turn, strings.ToUpper(a))
	if g.Seats[2].entry != "" {
		t.Fatal("the same twice")
	}
	answer(g, 2, "r")
	old := g.Turn
	g.Tick(60000)
	for _, text := range []string{"some answer", "3"} { // typed while writing, came too late
		g.Say(0, old, text)
		if it := g.last(); it.To != 0 {
			t.Fatal("a late answer got out", it)
		}
	}
	old = g.Turn
	g.Say(0, g.Turn, "9")
	if !strings.HasPrefix(g.last().Text, "Vote 1") {
		t.Fatal(g.last())
	}
	g.Say(0, g.Turn, "nice ones")
	if it := g.last(); it.Style != proto.StChat {
		t.Fatal(it)
	}
	g.Tick(40000)
	g.Say(0, old, "1")
	if g.last().To != 0 {
		t.Fatal("a late vote got out")
	}
	old = g.Turn
	g.Say(1, old, "3") // between rounds a number is talk
	if g.last().Style != proto.StChat {
		t.Fatal(g.last())
	}
	g.Tick(15000)
	g.Say(1, old, "that was good")
	if g.last().Style != proto.StChat {
		t.Fatal("talk typed between rounds is talk", g.last())
	}
}

func TestFits(t *testing.T) {
	for _, c := range []struct {
		l, s string
		ok   bool
	}{{"ABC", "all bears count", true}, {"ABC", "\"All\" (big) - cats!", true}, {"ABC", "all bears", false},
		{"ABC", "all cats bite", false}, {"ABC", "all bears count daily", false}, {"ABC", "", false}, {"ABC", "all-in bears can't", true}} {
		if got := Fits(c.l, c.s); (got == "") != c.ok {
			t.Errorf("%s %q: %q", c.l, c.s, got)
		}
	}
}

func TestDealAndBots(t *testing.T) {
	t.Parallel()
	rng := rand.New(rand.NewPCG(1, 2))
	for i := range 20000 {
		l := Deal(rng, 3+i%5)
		s := bot.Write(rng, l)
		if why := Fits(l, s); why != "" || len(s) > proto.MaxLen+16 {
			t.Fatalf("%s: %q: %s", l, s, why)
		}
	}
}

func TestSeats(t *testing.T) {
	g := New(3, Defaults())
	if g.Join("BOB") != 0 || g.Join("BOB") != 1 || g.Seats[1].Name != "BOB2" || g.Join("LONGNAME") != 2 || g.Join("LONGNAME") != 3 {
		t.Fatal("names")
	}
	if g.Seats[3].Name != "LONGNAM2" {
		t.Fatal(g.Seats[3].Name)
	}
	g.Seats[1].Score = 12
	g.Drop(1)
	if g.Join("BOB2") != 1 || g.Seats[1].Score != 12 {
		t.Fatal("a dropped player's score is gone")
	}
	for i := range proto.Seats - 4 {
		g.Join(fmt.Sprintf("X%d", i))
	}
	if g.Join("LATE") != -1 {
		t.Fatal("an eleventh seat")
	}
	for i := range g.Seats {
		g.Drop(i)
	}
	if g.Seats[0].Used || g.Phase != proto.PhWait || len(g.Log) != 0 {
		t.Fatal("an empty room starts afresh")
	}
}

// One person and three bots, whole games: every phase, someone wins.
func TestBotsPlay(t *testing.T) {
	t.Parallel()
	for seed := range uint64(50) {
		g := New(seed, Defaults())
		g.Join("ME")
		g.Start(0)
		for n := 0; g.Phase != proto.PhOver; n++ {
			if n > 200000 {
				t.Fatal("no end", seed)
			}
			g.Tick(50)
			if g.present() != 4 {
				t.Fatal("players", g.present())
			}
		}
		if s := g.Seats[g.Winner].Score; s < 30 {
			t.Fatal(s)
		}
	}
}

func TestSlowDown(t *testing.T) {
	g := New(1, Defaults())
	g.Join("ME")
	n := len(g.Log)
	for range 50 {
		g.Say(0, g.Turn, "spam")
	}
	if got := len(g.Log) - n; got != burst+1 {
		t.Fatal(got)
	}
}

// The only player's link is cut: the game stands still for them, then ends.
func TestAlone(t *testing.T) {
	g := New(3, Defaults())
	g.Join("ME")
	g.Start(0)
	g.Tick(5000)
	clock, round := g.Clock, g.Round
	g.Lose(0)
	g.Tick(20000)
	if g.Join("ME") != 0 || g.Clock != clock || g.Round != round || g.Phase != proto.PhWrite {
		t.Fatal("the game did not wait")
	}
	g.Tick(100)
	g.Tick(100)
	if g.Clock != clock-100 {
		t.Fatal("the game did not go on", clock, g.Clock)
	}
	g.Lose(0)
	g.Tick(holdFor + 1)
	if g.Phase != proto.PhWait || g.Seats[0].Used {
		t.Fatal("the game waits for ever")
	}
}
