package server

import (
	"fmt"
	"math/rand/v2"
	"net"
	"strings"
	"testing"
	"time"

	"fujiacro/internal/client"
	"fujiacro/internal/game"
	"fujiacro/internal/proto"
)

func TestWrap(t *testing.T) {
	texts := []string{"", "short", "The quick brown fox jumps over the lazy dog and then some more of it",
		strings.Repeat("W", 64), "a " + strings.Repeat("b", 40) + " c"}
	for cols := proto.MinCols; cols <= proto.MaxCols; cols++ {
		for _, text := range texts {
			for style := range proto.NStyles {
				ls := Wrap(game.Item{Style: style, Lead: "LONGNAME", Text: text}, cols, false)
				all := ""
				for i, l := range ls {
					if len(l.Text) > cols {
						t.Fatalf("%d columns: %q", cols, l.Text)
					}
					if i > 0 && l.Text[0] != ' ' {
						t.Fatalf("%d columns: %q is not set in", cols, l.Text)
					}
					all += l.Text
				}
				if strip(all) != strip(ls[0].Text[:ls[0].Lead]+text) {
					t.Fatalf("%d columns: %q became %q", cols, text, all)
				}
			}
		}
	}
}
func strip(s string) string { return strings.NewReplacer(" ", "", "\n", "").Replace(s) }

func start(t *testing.T, set game.Settings) (*Server, string) {
	t.Helper()
	s := New(7, set)
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	stop := make(chan struct{})
	go s.Serve(ln)
	go s.Run(10*time.Millisecond, stop)
	t.Cleanup(func() { close(stop); ln.Close() })
	return s, ln.Addr().String()
}

var quick = game.Settings{Write: 1, Vote: 1, Talk: 1, Goal: 8, Bots: 4}

func join(t *testing.T, addr, name string, sh client.Shape) *client.Client {
	t.Helper()
	c, err := client.Dial(addr)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close() })
	if err := c.Hello("dev1", name, sh, name == ""); err != nil {
		t.Fatal(err)
	}
	if err := c.Until(5*time.Second, func() bool { return c.Commits > 0 }); err != nil {
		t.Fatal(name, err)
	}
	return c
}

func text(c *client.Client) string {
	var b strings.Builder
	for _, l := range c.Lines {
		b.WriteString(l.Text + "\n")
	}
	return b.String()
}

// A whole game at every shape of screen, on links that garble and lose
// bytes: every client ends with the same rows as one on a clean link.
func TestGameOnBadLinks(t *testing.T) {
	t.Parallel()
	_, addr := start(t, quick)
	shapes := []client.Shape{{Cols: 80}, {Cols: 40}, {Cols: 32}, {Cols: 20}, {Cols: 16, Caps: proto.CapUpper}, {Cols: 16, Caps: proto.CapUpper}}
	var cs []*client.Client
	for i, sh := range shapes {
		sh.Hist, sh.ID = 20, [2]byte{1, byte(i)}
		name := ""
		if i == 0 {
			name = "ANN"
		}
		c := join(t, addr, name, sh)
		c.Lines = nil
		cs = append(cs, c)
	}
	rng := rand.New(rand.NewPCG(5, 5))
	cs[5].Garble = func(b byte) (byte, bool) {
		switch rng.IntN(400) {
		case 0:
			return b ^ 0x11, true
		case 1:
			return 0, false
		}
		return b, true
	}
	if err := cs[0].Start(); err != nil {
		t.Fatal(err)
	}
	errs := make(chan error, len(cs))
	for i, c := range cs {
		go func() {
			err := c.Until(60*time.Second, func() bool { return c.Phase() == proto.PhOver })
			if err == nil {
				err = c.Until(6*time.Second, func() bool {
					all := strings.ToUpper(strip(text(c)))
					return strings.Contains(all, "WINSTHEGAMEWITH") && strings.HasSuffix(all, "POINTS!")
				})
			}
			if err != nil {
				err = fmt.Errorf("%d columns, %d resyncs, phase %d: %w\n%s", shapes[i].Cols, c.Resyncs, c.Phase(), err, text(c))
			}
			errs <- err
		}()
	}
	for range cs {
		if err := <-errs; err != nil {
			t.Fatal(err)
		}
	}
	if cs[5].Resyncs == 0 {
		t.Fatal("the bad link wasn't")
	}
	tail := func(c *client.Client) string {
		s := strings.ToUpper(text(c))
		return s[strings.Index(s, "ROUND 1:"):]
	}
	if a, b := tail(cs[4]), tail(cs[5]); a != b {
		t.Fatalf("clean:\n%s\nbad link (%d resyncs):\n%s", a, cs[5].Resyncs, b)
	}
	t.Logf("%d resyncs\n%s", cs[5].Resyncs, text(cs[3]))
}

func TestRejoin(t *testing.T) {
	t.Parallel()
	s, addr := start(t, quick)
	sh := client.Shape{Cols: 40, Hist: 10, ID: [2]byte{9, 9}}
	a := join(t, addr, "ANN", sh)
	b := join(t, addr, "ANN", client.Shape{Cols: 40, ID: [2]byte{9, 8}})
	if b.Player(b.Seat()).Name != "ANN2" {
		t.Fatal("two of the same name")
	}
	r := s.Room("dev1")
	r.mu.Lock()
	r.g.Seats[a.Seat()].Score = 5
	r.mu.Unlock()
	c := join(t, addr, "ANN", sh) // the old link still up: the same machine takes its seat
	if c.Seat() != a.Seat() || c.Player(c.Seat()).Score != 5 {
		t.Fatal("not its seat")
	}
	c.Close()
	b.Until(3*time.Second, func() bool { return b.Player(a.Seat()).Flags&proto.SfConn == 0 })
	d := join(t, addr, "ANN", client.Shape{Cols: 40, ID: [2]byte{1, 2}}) // switched off and on
	if d.Seat() != a.Seat() || d.Player(d.Seat()).Score != 5 {
		t.Fatal("a dropped player's seat")
	}
}

func TestPrivateStaysPrivate(t *testing.T) {
	t.Parallel()
	_, addr := start(t, game.Settings{Write: 60, Vote: 60, Talk: 60, Goal: 30, Bots: 4})
	a := join(t, addr, "ANN", client.Shape{Cols: 80, Hist: 40})
	b := join(t, addr, "BOB", client.Shape{Cols: 80, Hist: 40})
	a.Start()
	a.Until(3*time.Second, func() bool { return a.Phase() == proto.PhWrite })
	a.Say("zebra zebra zebra zebra zebra zebra zebra zebra")
	if err := a.Until(3*time.Second, func() bool { return strings.Contains(text(a), "put . first") }); err != nil {
		t.Fatal(err)
	}
	a.Bye()
	b.Until(3*time.Second, func() bool { return strings.Contains(text(b), "ANN has gone") })
	c := join(t, addr, "ANN", client.Shape{Cols: 80, Hist: 40}) // the seat again: what was said to it before is gone
	c.Until(time.Second, func() bool { return false })
	for _, x := range []*client.Client{b, c} {
		if strings.Contains(text(x), "put . first") {
			t.Fatal(text(x))
		}
	}
}

// A client with little room asks for old rows, up and down, and for the
// scores; one with few letters gets no others.
func TestOldRows(t *testing.T) {
	t.Parallel()
	_, addr := start(t, game.Settings{Write: 60, Vote: 60, Talk: 60, Goal: 30, Bots: 4})
	a := join(t, addr, "ANN", client.Shape{Cols: 16, Hist: 5, Caps: proto.CapUpper | proto.CapFew})
	a.Say("isn't it (almost) time, Bob? #1!")
	a.Scores()
	if err := a.Until(3*time.Second, func() bool { return strings.Contains(strip(text(a)), "SCORES:ANN0.FIRSTTO30.") }); err != nil {
		t.Fatal(err, text(a))
	}
	if !strings.Contains(strip(text(a)), "ISNTIT-ALMOST-TIME.BOB?NO.1.") {
		t.Fatal(text(a))
	}
	n := len(a.Lines)
	for _, up := range []bool{false, true} {
		a.Old = nil
		at, want := a.Lines[n-5].Num, []client.Line{a.Lines[n-5], a.Lines[n-4], a.Lines[n-3]}
		if up {
			want = []client.Line{a.Lines[n-5], a.Lines[n-6], a.Lines[n-7]}
		}
		a.Again(at, 3, up)
		a.Again(at+5, 9, false) // past the end: nothing
		if err := a.Until(3*time.Second, func() bool { return len(a.Old) >= 3 }); err != nil {
			t.Fatal(err)
		}
		a.Until(200*time.Millisecond, func() bool { return false })
		if fmt.Sprint(a.Old) != fmt.Sprint(want) {
			t.Fatalf("up %v: %v, not %v", up, a.Old, want)
		}
	}
	if len(a.Lines) != n || a.Resyncs != 0 {
		t.Fatal("the count of rows was upset")
	}
}

func TestErrorsAndRooms(t *testing.T) {
	t.Parallel()
	_, addr := start(t, quick)
	c, err := client.Dial(addr)
	if err != nil {
		t.Fatal(err)
	}
	defer c.Close()
	c.ListRooms(false)
	if err := c.Until(3*time.Second, func() bool { return len(c.Rooms) == 4 }); err != nil {
		t.Fatal(err)
	}
	c.Hello("nowhere", "ANN", client.Shape{Cols: 40}, false)
	c.Until(3*time.Second, func() bool { return c.Err == proto.ErrNoRoom })
	c.Hello("room1", "ANN", client.Shape{Cols: 5}, false)
	if err := c.Until(3*time.Second, func() bool { return c.Err == proto.ErrCaps }); err != nil {
		t.Fatal(err)
	}
}
