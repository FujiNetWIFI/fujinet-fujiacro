# adamrun, on adamcore's library (~/Workspace/adamcore, built with cmake in build/)
ADAMCORE ?= $(HOME)/Workspace/adamcore
adamrun: adamrun.c $(ADAMCORE)/build/libadamcore.a
	$(CC) -O2 -Wall -Wextra -I$(ADAMCORE)/include -o $@ adamrun.c $(ADAMCORE)/build/libadamcore.a -lm -lpthread
