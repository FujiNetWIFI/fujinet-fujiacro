package server

import (
	"bufio"
	"bytes"
	"log"
	"net"
	"strings"
	"sync"
	"time"

	"fujiacro/internal/proto"
)

// Stream timing (package vars so tests can change them).
var (
	PushEvery  = 50 * time.Millisecond  // how often to look for changes
	Idle       = 35 * time.Second       // no frame from the client: drop it
	QuietAfter = 500 * time.Millisecond // a quiet credit counts once nothing has gone out this long
)

// MaxConns is how many clients are served at once; more are hung up on.
var MaxConns int64 = 256

const keepLines = 128 // rows kept for a client that lost some
const maxAgain = 32   // frames waiting, past which no old rows are added

// Serve accepts stream clients on ln until it fails.
func (s *Server) Serve(ln net.Listener) error {
	for {
		nc, err := ln.Accept()
		if err != nil {
			return err
		}
		if s.conns.Add(1) > MaxConns {
			s.conns.Add(-1)
			nc.Close()
			continue
		}
		go func() {
			defer s.conns.Add(-1)
			s.handle(nc)
		}()
	}
}

// Listen serves on addr (":9917") in the background.
func (s *Server) Listen(addr string) (net.Addr, error) {
	ln, err := net.Listen("tcp", addr)
	if err != nil {
		return nil, err
	}
	log.Printf("stream on %s", ln.Addr())
	go func() { log.Println("stream:", s.Serve(ln)) }()
	return ln.Addr(), nil
}

// conn is one client. Lock order: the room's mutex, then the conn's. seat
// belongs to the room's.
type conn struct {
	s    *Server
	nc   net.Conn
	seat int
	bye  bool // it said goodbye: not a cut link
	from int  // what was said to its seat before this was to someone else

	mu      sync.Mutex
	room    *Room
	name    string
	id      [2]byte
	watch   bool
	cols    int
	hist    int
	upper   bool
	few     bool
	plat    byte
	last    []byte   // the STATE the client has once q is out
	q       [][]byte // frames waiting to go out
	sent    uint8    // encoded bytes sent, mod 256
	taken   uint8    // bytes the client took, mod 256
	lastSeq byte
	acked   bool
	ack     bool
	ackSeq  byte

	heard   int    // the last thing said that is in lines
	lines   []Line // its chat, as rows
	first   int    // the number of lines[0]
	next    int    // the row to send next
	restart bool   // the next row sent begins the count again

	wrote time.Time
	kick  chan struct{}
	done  chan struct{}
}

func (s *Server) handle(nc net.Conn) {
	if tc, ok := nc.(*net.TCPConn); ok {
		tc.SetNoDelay(true)
	}
	c := &conn{s: s, nc: nc, seat: -1, kick: make(chan struct{}, 1), done: make(chan struct{})}
	defer nc.Close()
	go c.writer()
	c.reader()
	close(c.done)
	if r := c.roomOf(); r != nil {
		r.part(c)
	}
}

func (c *conn) roomOf() *Room {
	c.mu.Lock()
	defer c.mu.Unlock()
	return c.room
}

func (c *conn) poke() {
	select {
	case c.kick <- struct{}{}:
	default:
	}
}

func (c *conn) reader() {
	br := bufio.NewReader(c.nc)
	var buf []byte
	for {
		c.nc.SetReadDeadline(time.Now().Add(Idle))
		b, err := br.ReadByte()
		if err != nil {
			return
		}
		if b != 0 {
			if len(buf) < 2*proto.MaxFrame {
				buf = append(buf, b)
			}
			continue
		}
		raw, ok := proto.COBSDecode(buf)
		buf = buf[:0]
		if !ok {
			continue // noise, or a lost byte's frame
		}
		if typ, p, ok := proto.Unframe(raw); ok && !c.frame(typ, p) {
			return
		}
	}
}

// ident reads a padded field: capitals, digits and a few marks.
func ident(b []byte) string {
	if i := bytes.IndexByte(b, 0); i >= 0 {
		b = b[:i]
	}
	return strings.Map(func(r rune) rune {
		if r >= 'A' && r <= 'Z' || r >= '0' && r <= '9' || r == '-' || r == '_' {
			return r
		}
		return -1
	}, strings.ToUpper(string(b)))
}

func (c *conn) queue(typ byte, payload []byte) { c.q = append(c.q, proto.Frame(typ, payload)) }

// frame handles one frame; false hangs up.
func (c *conn) frame(typ byte, p []byte) bool {
	switch typ {
	case proto.SCHello:
		if len(p) < proto.HelloLen {
			return false
		}
		if old := c.roomOf(); old != nil {
			old.part(c)
		}
		r := c.s.Room(ident(p[proto.HRoom : proto.HRoom+proto.RoomLen]))
		c.mu.Lock()
		c.last, c.q, c.acked, c.ack = nil, nil, false, false
		c.heard, c.lines, c.first, c.next, c.restart = 0, nil, 0, 0, true
		c.name = ident(p[proto.HName : proto.HName+proto.NameLen])
		copy(c.id[:], p[proto.HID:])
		c.cols, c.hist = int(p[proto.HCols]), int(p[proto.HHist])
		c.upper, c.few, c.plat = p[proto.HCaps]&proto.CapUpper != 0, p[proto.HCaps]&proto.CapFew != 0, p[proto.HPlat]
		c.watch = p[proto.HFlags]&proto.HelloWatch != 0 || c.name == ""
		e := byte(0)
		switch {
		case p[proto.HVersion] != proto.Version:
			e = proto.ErrVersion
		case c.cols < proto.MinCols || c.cols > proto.MaxCols:
			e = proto.ErrCaps
		case r == nil:
			e = proto.ErrNoRoom
		}
		if e != 0 {
			c.queue(proto.CSError, []byte{e})
			r = nil
		}
		c.room = nil
		c.mu.Unlock()
		if r != nil {
			r.join(c)
			c.mu.Lock()
			c.room = r
			c.mu.Unlock()
		}
	case proto.SCRooms:
		list := c.s.Rooms(len(p) > 0 && p[0] == 1)
		c.mu.Lock()
		for i, ri := range list {
			c.queue(proto.CSRoom, append([]byte{byte(i), byte(len(list))}, record(ri)...))
		}
		c.mu.Unlock()
	case proto.SCAct:
		if len(p) < 2 {
			return false
		}
		r := c.roomOf()
		if r == nil {
			return true
		}
		r.mu.Lock()
		c.mu.Lock()
		again := c.acked && p[0] == c.lastSeq
		c.lastSeq, c.acked, c.ack, c.ackSeq = p[0], true, true, p[0]
		c.mu.Unlock()
		if !again {
			c.act(r, p[1], p[2:])
		}
		r.mu.Unlock()
	case proto.SCResync:
		if len(p) < 3 { // taken, next16
			return false
		}
		c.mu.Lock()
		log.Printf("stream %s: resync (the client lost a frame)", c.nc.RemoteAddr())
		c.last, c.q, c.taken = nil, nil, p[0]
		c.next = min(max(int(p[1])|int(p[2])<<8, c.first), c.next)
		c.restart = true
		c.mu.Unlock()
	case proto.SCCredit:
		if len(p) > 0 {
			c.mu.Lock()
			c.taken = p[0]
			if int(c.sent-c.taken) > proto.Window {
				c.taken = c.sent // credit for more than was sent: don't wedge
			}
			// a quiet credit when nothing has gone out for a while either:
			// what the counts still differ by was lost on the way
			if len(p) > 1 && p[1] == proto.CreditQuiet && time.Since(c.wrote) > QuietAfter {
				c.sent = c.taken
			}
			c.mu.Unlock()
		}
	case proto.SCRows: // row16, how many, 1: going up from there
		if len(p) < 4 {
			return false
		}
		c.mu.Lock()
		if len(c.q) < maxAgain { // (a client that asks and asks waits its turn)
			c.again(int(p[0])|int(p[1])<<8, int(p[2]), p[3] == 1)
		}
		c.mu.Unlock()
	case proto.SCPing:
		c.mu.Lock()
		c.ack, c.ackSeq = true, 0 // answered with a commit
		c.mu.Unlock()
	case proto.SCBye:
		c.bye = true
		return false
	default:
		return true
	}
	c.poke()
	return true
}

// act applies one action (the room's lock held).
func (c *conn) act(r *Room, act byte, a []byte) {
	if c.seat < 0 {
		return
	}
	switch act {
	case proto.ActSay:
		if len(a) >= 1 {
			r.g.Say(c.seat, a[0], string(a[1:]))
		}
	case proto.ActStart:
		r.g.Start(c.seat)
	case proto.ActList:
		r.g.List(c.seat)
	case proto.ActScore:
		r.g.Scores(c.seat)
	case proto.ActLeave:
		r.g.Drop(c.seat)
		c.seat = -1
	}
	for o := range r.conns { // everyone hears of it now, not at the next look
		o.poke()
	}
}

func (c *conn) writer() {
	tk := time.NewTicker(PushEvery)
	defer tk.Stop()
	for {
		select {
		case <-c.done:
			return
		case <-tk.C:
		case <-c.kick:
		}
		if err := c.push(); err != nil {
			c.nc.Close()
			return
		}
	}
}

// push queues what the client lacks, if nothing is waiting and it isn't
// behind, then sends as much as its credit allows.
func (c *conn) push() error {
	if r := c.roomOf(); r != nil {
		r.mu.Lock()
		c.mu.Lock()
		c.listen(r)
		if len(c.q) == 0 && (c.ack || int(c.sent-c.taken) <= proto.Window/2) {
			c.build(r)
		}
		c.mu.Unlock()
		r.mu.Unlock()
	}
	return c.flush()
}

// listen breaks what has been said since into the client's rows.
func (c *conn) listen(r *Room) {
	fresh := c.heard == 0
	for _, it := range r.g.Log {
		if it.N <= c.heard || it.To >= 0 && (it.To != c.seat || it.N <= c.from) {
			continue
		}
		if c.few {
			it.Text = Few(it.Text)
		}
		c.lines = append(c.lines, Wrap(it, c.cols, c.upper)...)
	}
	c.heard = r.g.Said()
	keep := keepLines
	if fresh { // of what was said before it came, only what it asked for
		keep = min(keep, max(c.hist, 1))
	}
	if n := len(c.lines) - keep; n > 0 {
		c.lines = append([]Line(nil), c.lines[n:]...)
		c.first += n
		if c.next < c.first {
			c.next, c.restart = c.first, true
		}
	}
}

// build queues the STATE, if it changed, and the next rows of chat.
func (c *conn) build(r *Room) {
	st := r.g.State(c.seat)
	if c.ack || !bytes.Equal(st, c.last) {
		for _, p := range proto.Patches(c.last, st) {
			c.queue(proto.CSPatch, p)
		}
		var seq byte
		if c.ack {
			seq = c.ackSeq
		}
		c.queue(proto.CSCommit, []byte{seq})
		c.last, c.ack = st, false
	}
	for i := 0; i < 4 && c.next < c.first+len(c.lines); i++ {
		l := c.lines[c.next-c.first]
		style := l.Style
		if c.restart {
			style |= proto.LineRestart
			c.restart = false
		}
		c.queue(proto.CSLine, append([]byte{byte(c.next), byte(c.next >> 8), style, l.Seat, l.Lead}, l.Text...))
		c.next++
	}
}

// again queues n old rows from number at on, or from there up: only what
// the client has been sent, and we still have. The count goes on as it was.
func (c *conn) again(at, n int, up bool) {
	for ; n > 0 && at >= c.first && at < c.next; n-- {
		l := c.lines[at-c.first]
		c.queue(proto.CSLine, append([]byte{byte(at), byte(at >> 8), l.Style | proto.LineAgain, l.Seat, l.Lead}, l.Text...))
		if up {
			at--
		} else {
			at++
		}
	}
}

// flush sends the queue's head as far as the client's credit goes.
func (c *conn) flush() error {
	c.mu.Lock()
	inflight := int(c.sent - c.taken)
	var out []byte
	for len(c.q) > 0 && inflight+len(out)+len(c.q[0]) <= proto.Window {
		out = append(out, c.q[0]...)
		c.q = c.q[1:]
	}
	c.sent += uint8(len(out))
	if len(out) > 0 {
		c.wrote = time.Now()
	}
	c.mu.Unlock()
	if len(out) == 0 {
		return nil
	}
	c.nc.SetWriteDeadline(time.Now().Add(Idle))
	_, err := c.nc.Write(out)
	return err
}
