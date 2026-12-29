// acrod is FujiAcro's server: the rooms on a stream port.
package main

import (
	"flag"
	"fmt"
	"log"
	"os"
	"os/signal"
	"syscall"
	"time"

	"fujiacro/internal/game"
	"fujiacro/internal/lobby"
	"fujiacro/internal/proto"
	"fujiacro/internal/server"
)

func env(k, def string) string {
	if v := os.Getenv(k); v != "" {
		return v
	}
	return def
}

// platforms the lobby can list a client image for (ACRO_CLIENT_<NAME>)
var platforms = []struct{ env, lobby string }{
	{"ATARI", "atari"}, {"APPLE2", "apple2"}, {"COCO", "coco"}, {"MSDOS", "msdos"}, {"ADAM", "adam"},
	{"INTV", "intv"}, {"O2", "o2"}, {"ZXSPECTRUM", "spectrum"}, {"H89", "h89"},
}

func main() {
	dev := game.Defaults()
	addr := flag.String("stream", env("ACRO_STREAM_ADDR", fmt.Sprintf(":%d", proto.Port)), "stream listen address")
	seed := flag.Uint64("seed", uint64(time.Now().UnixNano()), "the rooms' luck")
	cheader := flag.Bool("cheader", false, "write src/proto.h to stdout and exit")
	flag.IntVar(&dev.Write, "write", dev.Write, "dev rooms: seconds to write")
	flag.IntVar(&dev.Vote, "vote", dev.Vote, "dev rooms: seconds to vote")
	flag.IntVar(&dev.Talk, "talk", dev.Talk, "dev rooms: seconds between rounds")
	flag.IntVar(&dev.Goal, "goal", dev.Goal, "dev rooms: points to win")
	flag.IntVar(&dev.Bots, "bots", dev.Bots, "dev rooms: bots fill up to this many")
	flag.Parse()
	if *cheader {
		proto.CHeader(os.Stdout)
		return
	}
	if dev.Write < 1 || dev.Vote < 1 || dev.Talk < 1 || dev.Goal < 1 {
		log.Fatal("the dev rooms' settings are at least 1")
	}
	s := server.New(*seed, dev)
	stop, done := make(chan struct{}), make(chan struct{})
	if lb := os.Getenv("ACRO_LOBBY"); lb != "" {
		ep := map[string]string{"qa": lobby.QA, "prod": lobby.Prod}[lb]
		if ep == "" {
			ep = lb
		}
		cfg := lobby.Config{Endpoint: ep, Game: "FujiAcro", AppKey: proto.AppKey, Seats: proto.Seats,
			Region: env("ACRO_REGION", "us"), ServerURL: env("ACRO_SERVER_URL", fmt.Sprintf("tcp://localhost:%d/", proto.Port))}
		for _, p := range platforms {
			if u := os.Getenv("ACRO_CLIENT_" + p.env); u != "" {
				cfg.Clients = append(cfg.Clients, lobby.Client{Platform: p.lobby, URL: u})
			}
		}
		pub := lobby.New(cfg)
		table := func(ri server.RoomInfo) lobby.Table {
			return lobby.Table{ID: ri.ID, Name: ri.Name, Players: ri.Humans}
		}
		s.OnChange = func(ri server.RoomInfo) { pub.Notify(table(ri)) }
		var ts []lobby.Table
		for _, ri := range s.Rooms(false) {
			ts = append(ts, table(ri))
		}
		log.Printf("lobby: %s", cfg)
		go func() { pub.Run(ts, stop); close(done) }()
	} else {
		close(done)
	}
	if _, err := s.Listen(*addr); err != nil {
		log.Fatal(err)
	}
	go s.Run(50*time.Millisecond, stop)

	sig := make(chan os.Signal, 1)
	signal.Notify(sig, os.Interrupt, syscall.SIGTERM)
	<-sig
	close(stop)
	select {
	case <-done:
	case <-time.After(15 * time.Second):
	}
}
