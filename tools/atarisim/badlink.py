#!/usr/bin/env python3
"""badlink.py CUTS GARBLE -- a bad line in front of the rig's server: listens
on 9918, passes on to 9917. CUTS: seconds after a connection's start it is cut
("8,20": the first after 8, the second after 20, later ones never). GARBLE:
one byte in so many from the server is lost or changed (0: none)."""
import random, socket, sys, threading, time
cuts = [float(c) for c in sys.argv[1].split(",") if c]
garble = int(sys.argv[2])
rnd = random.Random(5)
def pipe(a, b, bad):
    try:
        while True:
            d = a.recv(4096)
            if not d:
                break
            if bad:
                o = bytearray()
                for c in d:
                    if rnd.randrange(bad) == 0:
                        if rnd.randrange(2):
                            continue
                        c ^= 1 << rnd.randrange(8)
                    o.append(c)
                d = bytes(o)
            b.sendall(d)
    except OSError:
        pass
    for s in (a, b):
        try: s.shutdown(socket.SHUT_RDWR)
        except OSError: pass
l = socket.socket(); l.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
l.bind(("127.0.0.1", 9918)); l.listen(5)
n = 0
while True:
    c, _ = l.accept()
    s = socket.create_connection(("127.0.0.1", 9917))
    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    print("link", n, time.time(), flush=True)
    threading.Thread(target=pipe, args=(c, s, 0), daemon=True).start()
    threading.Thread(target=pipe, args=(s, c, garble), daemon=True).start()
    if n < len(cuts):
        def cut(c=c, t=cuts[n]):
            time.sleep(t); print("cut", flush=True); c.shutdown(socket.SHUT_RDWR)
        threading.Thread(target=cut, daemon=True).start()
    n += 1
