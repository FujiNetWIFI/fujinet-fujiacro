// acromock writes the game screen at every machine's shape as JSON, for
// tools/mock/draw.py: the rules, the wrapping and the layout are the real
// ones; only the players are made up.
package main

import (
	"encoding/json"
	"os"
	"strings"

	"fujiacro/internal/client"
	"fujiacro/internal/game"
	"fujiacro/internal/screen"
	"fujiacro/internal/server"
)

type shot struct {
	Machine, Moment string
	Cells           screen.Screen
}

var machines = []struct {
	name string
	sh   screen.Shape
}{
	{"msdos", screen.Shape{Cols: 80, Rows: 25, Side: 18}},
	{"h89", screen.Shape{Cols: 80, Rows: 24, Scores: 1}},
	{"atari", screen.Shape{Cols: 40, Rows: 24, Scores: 2}},
	{"zx", screen.Shape{Cols: 32, Rows: 24, Scores: 2}},
	{"intv", screen.Shape{Cols: 20, Rows: 12, Scores: 1, Foot: 1}},
	{"o2", screen.Shape{Cols: 16, Rows: 7, Upper: true}},
}

func main() {
	set := game.Defaults()
	set.Bots = 0
	g := game.New(4, set)
	for _, n := range []string{"KATE", "OTTO", "PIXELPAL", "GLITCH", "REMY"} {
		g.Join(n)
	}
	var out []shot
	snap := func(moment, typed string) {
		for _, m := range machines {
			c := &client.Client{}
			copy(c.State[:], g.State(0))
			for _, it := range g.Log {
				if it.To <= 0 {
					for _, l := range server.Wrap(it, m.sh.ChatCols(), m.sh.Upper) {
						c.Lines = append(c.Lines, client.Line{Style: l.Style, Seat: l.Seat, Lead: l.Lead, Text: l.Text})
					}
				}
			}
			back, line := 0, typed
			if m.sh.Cols <= 20 && moment == "vote" {
				back, line = screen.Parked(m.sh, c.Lines), ""
			}
			scr := screen.Make(m.sh, c, line, back)
			if m.sh.Foot > 0 && moment == "write" { // the Intellivision's T9 strip
				for i, ch := range []byte("T9 everything") {
					scr[m.sh.Rows-1][i] = screen.Cell{Ch: ch, Role: screen.Note}
				}
			}
			out = append(out, shot{m.name, moment, scr})
		}
	}
	deal := func(letters string) { // these letters, whatever was dealt
		g.Letters = letters
		it := &g.Log[len(g.Log)-1]
		it.Text = it.Text[:strings.Index(it.Text, ":")+2] + strings.Join(strings.Split(letters, ""), " ")
	}
	say := func(seat int, text string) { g.Say(seat, g.Turn, text) }

	say(1, "evening all")
	say(0, "hi! first game on the new server")
	g.Tick(9000)
	g.Start(0)
	deal("RACE")
	say(1, "Robots Always Cheat Eventually")
	say(2, "Raccoons Ate Couch Entirely")
	say(3, "Rita adopts crusty elephants")
	say(4, "Really, Another Crossword Enthusiast?")
	g.Tick(21000)
	say(2, ". can I use the word xylophone")
	say(0, "Retired Astronauts Collect")
	g.Tick(12000)
	snap("write", "Retired Astronauts Collect E")
	say(0, "Retired Astronauts Collect Everything")
	g.Tick(27000)
	say(1, "raccoons. it has to be the raccoons")
	g.Tick(8000)
	say(4, "who hurt you, robots person")
	votes := func(who, want int) { // the entry want wrote, whatever its number
		for n := 1; n <= 5; n++ {
			say(who, string(rune('0'+n)))
			if g.VotedFor(who) == want {
				return
			}
		}
	}
	quiet := len(g.Log)
	votes(1, 2)
	votes(3, 0)
	g.Log = g.Log[:quiet]
	g.Tick(6000)
	snap("vote", "that couch was a gift")
	quiet = len(g.Log)
	votes(0, 2)
	votes(2, 0)
	votes(4, 2)
	g.Log = g.Log[:quiet]
	g.Tick(30000)
	say(2, "I'd like to thank the couch")
	g.Tick(4000)
	snap("results", "")
	json.NewEncoder(os.Stdout).Encode(out)
}
