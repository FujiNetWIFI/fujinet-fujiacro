// acrotap stands between a client under test and acrod, passes every byte
// on, and keeps the screen the client should show (internal/screen), for
// the rigs (tools/intvsim):
//
//	acrotap -cols 20 -out FILE LISTEN SERVER
//
// FILE holds two screens, with nothing typed: the chat at its end, and the
// chat parked at a vote's first entry. A row is its letters, a tab, and
// each cell's role and seat (a letter from A, a digit).
package main

import (
	"flag"
	"fmt"
	"io"
	"log"
	"net"
	"os"
	"strings"
	"time"

	"fujiacro/internal/client"
	"fujiacro/internal/screen"
)

var shapes = map[int]screen.Shape{
	40: {Cols: 40, Rows: 24, Scores: 2}, 32: {Cols: 32, Rows: 24, Scores: 2},
	20: {Cols: 20, Rows: 12, Scores: 1, Foot: 1}, 16: {Cols: 16, Rows: 7, Upper: true},
}

func write(path string, sh screen.Shape, c *client.Client) {
	var b strings.Builder
	for _, back := range []int{0, screen.Parked(sh, c.Lines)} {
		for _, row := range screen.Make(sh, c, "", back) {
			var text, roles strings.Builder
			for _, cell := range row {
				text.WriteByte(cell.Ch)
				fmt.Fprintf(&roles, "%c%d", 'A'+cell.Role, cell.Seat%10)
			}
			fmt.Fprintf(&b, "%s\t%s\n", text.String(), roles.String())
		}
	}
	if err := os.WriteFile(path+".new", []byte(b.String()), 0o644); err != nil {
		log.Fatal(err)
	}
	if err := os.Rename(path+".new", path); err != nil {
		log.Fatal(err)
	}
}

func serve(console net.Conn, server, path string, sh screen.Shape) {
	defer console.Close()
	acrod, err := net.Dial("tcp", server)
	if err != nil {
		log.Print(err)
		return
	}
	defer acrod.Close()
	// our own client, fed the same bytes over a connection to ourselves
	l, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		log.Fatal(err)
	}
	c, err := client.Dial(l.Addr().String())
	if err != nil {
		log.Fatal(err)
	}
	copied, err := l.Accept()
	if err != nil {
		log.Fatal(err)
	}
	l.Close()
	go io.Copy(io.Discard, copied) // (what it says is not the console's word)
	go func() {
		for {
			_, err := c.Step(time.Second)
			if err == client.ErrTimeout {
				continue
			}
			if err != nil {
				return
			}
			if c.Commits > 0 {
				write(path, sh, c)
			}
		}
	}()
	go func() {
		io.Copy(acrod, console)
		acrod.Close()
	}()
	io.Copy(io.MultiWriter(console, copied), acrod)
	copied.Close()
}

func main() {
	cols := flag.Int("cols", 20, "the client's columns: 40, 32, 20 or 16")
	path := flag.String("out", "tap.txt", "where the screens go")
	flag.Parse()
	sh, ok := shapes[*cols]
	if !ok || flag.NArg() != 2 {
		log.Fatal("usage: acrotap [-cols N] [-out FILE] LISTEN SERVER")
	}
	l, err := net.Listen("tcp", flag.Arg(0))
	if err != nil {
		log.Fatal(err)
	}
	for {
		console, err := l.Accept()
		if err != nil {
			log.Fatal(err)
		}
		go serve(console, flag.Arg(1), *path, sh)
	}
}
