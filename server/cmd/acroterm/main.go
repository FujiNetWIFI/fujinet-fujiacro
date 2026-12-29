// acroterm plays FujiAcro from a terminal, at any 8-bit screen's shape:
//
//	acroterm -room room1 -name ANN fujinet.online:9917
//	acroterm -shape 32 -room dev1 -name ANN localhost:9917
//	acroterm -list localhost:9917
package main

import (
	"flag"
	"fmt"
	"log"
	"math/rand/v2"
	"os"
	"os/exec"
	"strings"
	"time"

	"fujiacro/internal/client"
	"fujiacro/internal/proto"
	"fujiacro/internal/screen"
)

var shapes = map[int]screen.Shape{
	80: {Cols: 80, Rows: 24, Side: 18}, 40: {Cols: 40, Rows: 24, Scores: 2}, 32: {Cols: 32, Rows: 24, Scores: 2},
	20: {Cols: 20, Rows: 12, Scores: 1, Foot: 1}, 16: {Cols: 16, Rows: 7, Upper: true},
}

var names = []int{92, 93, 96, 91, 94, 95, 32, 33, 36, 35} // a seat's colour

func colour(c screen.Cell) string {
	switch c.Role {
	case screen.Head, screen.Clock:
		return "97;44"
	case screen.Letter:
		return "93;44"
	case screen.Lit:
		return "92;44"
	case screen.Late:
		return "91;44"
	case screen.Name:
		return fmt.Sprint(names[c.Seat%len(names)])
	case screen.Me, screen.Number, screen.Win:
		return "1;97"
	case screen.System, screen.Hint:
		return "90"
	case screen.Note:
		return "36"
	case screen.Deal:
		return "93"
	}
	return "37"
}

func stty(args ...string) {
	c := exec.Command("stty", args...)
	c.Stdin = os.Stdin
	c.Run()
}

func main() {
	room := flag.String("room", "room1", "the room")
	name := flag.String("name", "", "your name (none: watch)")
	cols := flag.Int("shape", 80, "whose screen: 80, 40, 32, 20 or 16 columns")
	list := flag.Bool("list", false, "list the rooms and exit")
	flag.Parse()
	addr := "localhost:9917"
	if flag.NArg() > 0 {
		addr = flag.Arg(0)
	}
	c, err := client.Dial(addr)
	if err != nil {
		log.Fatal(err)
	}
	if *list {
		t := time.Now()
		c.ListRooms(false)
		if err := c.Until(5*time.Second, func() bool { return len(c.Rooms) > 0 && len(c.Rooms) == 4 }); err != nil {
			log.Fatal(err)
		}
		for _, r := range c.Rooms {
			fmt.Printf("%-8s %-12s %d of %d people\n", strings.TrimRight(string(r[:8]), "\x00"), strings.TrimRight(string(r[8:20]), "\x00"), r[20], r[21])
		}
		fmt.Println("in", time.Since(t).Round(time.Millisecond))
		return
	}
	sh, ok := shapes[*cols]
	if !ok {
		log.Fatal("no such shape")
	}
	cs := client.Shape{Cols: sh.ChatCols(), Hist: 60, Plat: proto.PlatTest, ID: [2]byte{byte(rand.IntN(255) + 1), byte(rand.IntN(256))}}
	if sh.Upper {
		cs.Caps = proto.CapUpper
	}
	if err := c.Hello(*room, *name, cs, *name == ""); err != nil {
		log.Fatal(err)
	}
	keys := make(chan byte, 64)
	stty("-icanon", "-echo", "min", "1")
	defer stty("sane")
	go func() {
		b := make([]byte, 1)
		for {
			if n, err := os.Stdin.Read(b); n == 0 || err != nil {
				close(keys)
				return
			}
			keys <- b[0]
		}
	}()
	fmt.Print("\x1b[2J")
	typed, back, turn := "", 0, byte(0)
	for {
		if _, err := c.Step(20 * time.Millisecond); err != nil && err != client.ErrTimeout {
			fmt.Println("\r\nThe server hung up:", err)
			return
		}
		if c.Err != 0 {
			fmt.Println("\r\nThe server says no:", c.Err)
			return
		}
	keysIn:
		for {
			select {
			case k, ok := <-keys:
				switch {
				case !ok || k == 4: // ^D
					c.Bye()
					fmt.Print("\x1b[0m\r\n")
					return
				case k == '\n' || k == '\r':
					if typed == "" {
						turn = c.State[proto.OTurn]
					}
					c.SayIn(turn, typed)
					typed, back = "", 0
				case k == 127 || k == 8:
					if typed != "" {
						typed = typed[:len(typed)-1]
					}
				case k == 21 || k == 16: // ^U ^P: back through the chat
					back = min(back+sh.ChatRows()/2, max(0, len(c.Lines)-sh.ChatRows()))
				case k == 14: // ^N
					back = max(0, back-sh.ChatRows()/2)
				case k >= ' ' && k < 127 && len(typed) < proto.SayLen:
					if typed == "" {
						turn = c.State[proto.OTurn]
					}
					typed += string(k)
				}
			default:
				break keysIn
			}
		}
		var b strings.Builder
		b.WriteString("\x1b[H")
		for _, row := range screen.Make(sh, c, typed, back) {
			for _, cell := range row {
				ch := string(cell.Ch)
				if cell.Ch == 0xB3 {
					ch = "│"
				}
				b.WriteString("\x1b[0;" + colour(cell) + "m" + ch)
			}
			b.WriteString("\x1b[0m\r\n")
		}
		fmt.Print(b.String())
	}
}
