// Package server runs FujiAcro's rooms and speaks the stream protocol
// (docs/PROTOCOL.md) to clients over TCP. The link is FujiNet Golf's.
package server

import (
	"log"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"fujiacro/internal/game"
	"fujiacro/internal/proto"
)

// RoomInfo is what the lobby and the room list show.
type RoomInfo struct {
	ID, Name             string
	Humans, Phase, Round int
}

// Server holds the rooms.
type Server struct {
	OnChange func(RoomInfo) // a room's people changed (the lobby)
	rooms    []*Room
	conns    atomic.Int64
}

// Room is one game and the connections in it.
type Room struct {
	ID, Name string
	Dev      bool

	mu    sync.Mutex
	g     *game.Game
	conns map[*conn]struct{}
	info  RoomInfo
}

// the public rooms; a host may change the settings
var roomDefs = []struct {
	id, name string
	set      func(*game.Settings)
}{
	{"room1", "THE LOUNGE", func(*game.Settings) {}},
	{"room2", "SPEED ROUND", func(s *game.Settings) { s.Write, s.Vote, s.Talk = 35, 25, 10 }},
	{"room3", "SLOW TYPERS", func(s *game.Settings) { s.Write, s.Vote, s.Talk = 100, 60, 20 }},
	{"room4", "NO BOTS", func(s *game.Settings) { s.Bots = 0 }},
}

// New makes a server with the public rooms and dev1..3 (listed only when
// asked for), which play by dev.
func New(seed uint64, dev game.Settings) *Server {
	s := &Server{}
	add := func(id, name string, isDev bool, set game.Settings) {
		r := &Room{ID: id, Name: name, Dev: isDev, g: game.New(seed+uint64(len(s.rooms)), set), conns: map[*conn]struct{}{}}
		r.info = r.infoLocked()
		s.rooms = append(s.rooms, r)
	}
	for _, d := range roomDefs {
		set := game.Defaults()
		d.set(&set)
		add(d.id, d.name, false, set)
	}
	for _, n := range []string{"1", "2", "3"} {
		add("dev"+n, "DEV "+n, true, dev)
	}
	return s
}

// Room is the room with id (any case), or nil.
func (s *Server) Room(id string) *Room {
	for _, r := range s.rooms {
		if strings.EqualFold(r.ID, id) {
			return r
		}
	}
	return nil
}

// Rooms lists the rooms (dev: the dev ones instead).
func (s *Server) Rooms(dev bool) (out []RoomInfo) {
	for _, r := range s.rooms {
		if r.Dev == dev {
			r.mu.Lock()
			out = append(out, r.infoLocked())
			r.mu.Unlock()
		}
	}
	return
}

// Run keeps the rooms' clocks until stop closes.
func (s *Server) Run(tick time.Duration, stop <-chan struct{}) {
	tk := time.NewTicker(tick)
	defer tk.Stop()
	last := time.Now()
	for {
		select {
		case <-stop:
			return
		case <-tk.C:
		}
		ms := time.Since(last).Milliseconds()
		last = last.Add(time.Duration(ms) * time.Millisecond)
		s.Advance(int(min(ms, 1000))) // a stalled server skips no phase
	}
}

// Advance moves every room on by ms.
func (s *Server) Advance(ms int) {
	for _, r := range s.rooms {
		r.mu.Lock()
		r.g.Tick(ms)
		i := r.infoLocked()
		changed := !r.Dev && i.Humans != r.info.Humans
		r.info = i
		r.mu.Unlock()
		if changed && s.OnChange != nil {
			s.OnChange(i)
		}
	}
}

func (r *Room) infoLocked() RoomInfo {
	return RoomInfo{ID: r.ID, Name: r.Name, Humans: r.g.Humans(), Phase: r.g.Phase, Round: r.g.Round}
}

func (r *Room) join(c *conn) {
	r.mu.Lock()
	defer r.mu.Unlock()
	c.seat, c.from = -1, r.g.Said()
	if !c.watch {
		for o := range r.conns { // the same machine on a new link: the old one is dead
			if o.seat >= 0 && o.name == c.name && o.id == c.id && c.id != [2]byte{} {
				c.seat, o.seat = o.seat, -1
				o.nc.Close()
			}
		}
		if c.seat < 0 {
			c.seat = r.g.Join(c.name)
		}
		if c.seat >= 0 {
			r.g.Welcome(c.seat)
		}
	}
	r.conns[c] = struct{}{}
	log.Printf("room %s: %q in seat %d (%d columns, platform %d)", r.ID, c.name, c.seat, c.cols, c.plat)
}

func (r *Room) part(c *conn) {
	r.mu.Lock()
	defer r.mu.Unlock()
	delete(r.conns, c)
	if c.bye {
		r.g.Drop(c.seat)
	} else {
		r.g.Lose(c.seat)
	}
	c.seat = -1
}

// record is a CS_ROOM record: id, name, people, seats, phase, round.
func record(ri RoomInfo) []byte {
	b := make([]byte, proto.RoomRec)
	copy(b[0:8], ri.ID)
	copy(b[8:20], ri.Name)
	b[20], b[21], b[22], b[23] = byte(ri.Humans), proto.Seats, byte(ri.Phase), byte(ri.Round)
	return b
}
