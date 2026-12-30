// Package client speaks the stream protocol from the player's side, as the
// 8-bit clients do (docs/PROTOCOL.md): for the tests and the terminal.
package client

import (
	"bufio"
	"errors"
	"net"
	"strings"
	"time"

	"fujiacro/internal/proto"
)

// Line is one row of chat.
type Line struct {
	Num               int
	Style, Seat, Lead byte
	Text              string
}

// Shape is what a client says of itself.
type Shape struct {
	Cols, Hist int
	Caps, Plat byte
	ID         [2]byte
}

// Client is one connection.
type Client struct {
	nc    net.Conn
	br    *bufio.Reader
	buf   []byte
	stage [proto.StateLen]byte
	owed  int
	seq   byte
	next  int
	lost  bool // asked for a resync: rows are deaf until the count begins again
	spoke time.Time
	heard time.Time // when a byte last came, or a quiet credit went

	Taken   uint8
	State   [proto.StateLen]byte
	Commits int
	Acked   byte
	Rooms   [][]byte
	Lines   []Line
	Old     []Line // rows sent again (Again)
	Err     byte
	Resyncs int
	Garble  func(b byte) (byte, bool) // tests: change or lose (false) a byte
}

func Dial(addr string) (*Client, error) {
	nc, err := net.DialTimeout("tcp", addr, 5*time.Second)
	if err != nil {
		return nil, err
	}
	return &Client{nc: nc, br: bufio.NewReader(nc)}, nil
}

func (c *Client) Close() error { return c.nc.Close() }

func (c *Client) send(typ byte, p []byte) error {
	c.spoke = time.Now()
	c.nc.SetWriteDeadline(time.Now().Add(5 * time.Second))
	_, err := c.nc.Write(proto.Frame(typ, p))
	return err
}

// Hello sits down in a room (or watches it).
func (c *Client) Hello(room, name string, sh Shape, watch bool) error {
	p := make([]byte, proto.HelloLen)
	p[proto.HVersion] = proto.Version
	if watch {
		p[proto.HFlags] = proto.HelloWatch
	}
	copy(p[proto.HRoom:proto.HRoom+proto.RoomLen], room)
	copy(p[proto.HName:proto.HName+proto.NameLen], name)
	copy(p[proto.HID:], sh.ID[:])
	p[proto.HCols], p[proto.HHist], p[proto.HCaps], p[proto.HPlat] = byte(sh.Cols), byte(sh.Hist), sh.Caps, sh.Plat
	c.lost, c.next = true, 0
	return c.send(proto.SCHello, p)
}

func (c *Client) ListRooms(dev bool) error {
	c.Rooms = nil
	if dev {
		return c.send(proto.SCRooms, []byte{1})
	}
	return c.send(proto.SCRooms, nil)
}

func (c *Client) act(a ...byte) error {
	if c.seq++; c.seq == 0 {
		c.seq = 1
	}
	return c.send(proto.SCAct, append([]byte{c.seq}, a...))
}

// Say sends a typed line.
func (c *Client) Say(text string) error { return c.SayIn(c.State[proto.OTurn], text) }

// SayIn sends a line typed while the turn was turn.
func (c *Client) SayIn(turn byte, text string) error {
	return c.act(append([]byte{proto.ActSay, turn}, text...)...)
}
func (c *Client) Start() error { return c.act(proto.ActStart) }

// Again asks for n old rows from number at on, or from there up.
func (c *Client) Again(at, n int, up bool) error {
	p := []byte{byte(at), byte(at >> 8), byte(n), 0}
	if up {
		p[3] = 1
	}
	return c.send(proto.SCRows, p)
}
func (c *Client) Scores() error { return c.act(proto.ActScore) }
func (c *Client) Bye() error    { return c.send(proto.SCBye, nil) }

func (c *Client) resync() error {
	c.lost = true
	c.Resyncs++
	return c.send(proto.SCResync, []byte{c.Taken, byte(c.next), byte(c.next >> 8)})
}

// ErrTimeout: nothing came.
var ErrTimeout = errors.New("client: timeout")

// Step reads and applies one frame, waiting at most d.
func (c *Client) Step(d time.Duration) (byte, error) {
	if time.Since(c.spoke) > 10*time.Second {
		if err := c.send(proto.SCPing, nil); err != nil {
			return 0, err
		}
	}
	if time.Since(c.heard) > time.Second { // silence: say what was taken, in case the counts differ
		c.heard = time.Now()
		if err := c.send(proto.SCCredit, []byte{c.Taken, proto.CreditQuiet}); err != nil {
			return 0, err
		}
	}
	c.nc.SetReadDeadline(time.Now().Add(d))
	for {
		b, err := c.br.ReadByte()
		if err != nil {
			var ne net.Error
			if errors.As(err, &ne) && ne.Timeout() {
				return 0, ErrTimeout
			}
			return 0, err
		}
		if c.Garble != nil {
			var ok bool
			if b, ok = c.Garble(b); !ok {
				continue
			}
		}
		c.Taken++
		c.heard = time.Now()
		if c.owed++; c.owed >= 48 {
			c.owed = 0
			if err := c.send(proto.SCCredit, []byte{c.Taken}); err != nil {
				return 0, err
			}
		}
		if b != 0 {
			c.buf = append(c.buf, b)
			continue
		}
		raw, ok := proto.COBSDecode(c.buf)
		c.buf = c.buf[:0]
		var typ byte
		var p []byte
		if ok {
			typ, p, ok = proto.Unframe(raw)
		}
		if !ok {
			return 0, c.resync()
		}
		return typ, c.apply(typ, p)
	}
}

func (c *Client) apply(typ byte, p []byte) error {
	switch typ {
	case proto.CSPatch:
		proto.ApplyPatch(c.stage[:], p)
	case proto.CSCommit:
		c.State = c.stage
		c.Commits++
		if len(p) > 0 && p[0] != 0 {
			c.Acked = p[0]
		}
	case proto.CSRoom:
		if len(p) >= 2+proto.RoomRec {
			c.Rooms = append(c.Rooms, append([]byte(nil), p[2:]...))
		}
	case proto.CSError:
		c.Err = p[0]
	case proto.CSLine:
		if len(p) < proto.LineHdr {
			break
		}
		n, style := int(p[0])|int(p[1])<<8, p[proto.LStyle]
		if style&proto.LineAgain != 0 {
			c.Old = append(c.Old, Line{n, style &^ proto.LineAgain, p[proto.LSeat], p[proto.LLead], string(p[proto.LineHdr:])})
			break
		}
		ahead := int(int16(uint16(n - c.next)))
		if style&proto.LineRestart != 0 {
			c.lost = false
			if ahead > 0 { // what was between is gone for good
				c.next, ahead = n, 0
			}
		}
		if c.lost || ahead < 0 { // deaf, or a row it has already
			break
		}
		if ahead > 0 {
			return c.resync()
		}
		c.next++
		c.Lines = append(c.Lines, Line{n, style &^ proto.LineRestart, p[proto.LSeat], p[proto.LLead], string(p[proto.LineHdr:])})
	}
	return nil
}

// Until steps until cond is true (or d passes).
func (c *Client) Until(d time.Duration, cond func() bool) error {
	end := time.Now().Add(d)
	for !cond() {
		left := time.Until(end)
		if left <= 0 {
			return ErrTimeout
		}
		if _, err := c.Step(min(left, 100*time.Millisecond)); err != nil && err != ErrTimeout {
			return err
		}
	}
	return nil
}

func (c *Client) Phase() int      { return int(c.State[proto.OPhase]) }
func (c *Client) Seat() int       { return int(c.State[proto.OSeat]) }
func (c *Client) Letters() string { return string(c.State[proto.OLetters:][:c.State[proto.ONLet]]) }

// Player is a seat as the STATE shows it.
type Player struct {
	Name         string
	Flags, Score byte
}

func (c *Client) Player(i int) Player {
	r := c.State[proto.OSeats+i*proto.SeatRec:][:proto.SeatRec]
	return Player{strings.TrimRight(string(r[:proto.NameLen]), "\x00"), r[proto.SFlags], r[proto.SScore]}
}
