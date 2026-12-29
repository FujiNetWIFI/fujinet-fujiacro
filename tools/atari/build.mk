# build.mk -- FujiAcro for the Atari 400/800/XL/XE (cc65, in the defoogi
# container: the top-level Makefile's `make atari` runs it). One program,
# ACRO.COM, on a disk picoboot starts; fujinet-lib is there for the appkeys.
B      := build/atari
R      := r2r/atari
FNLIB  := _cache/fujinet-lib/$(FUJINET_LIB)-atari

CFLAGS := -t atari -Os -Cl -O --cpu 6502 -DUSING_FUJINET_LIB=1 \
	-I src -I src/platform-specific -I src/atari -I gen -I $(FNLIB)
AFLAGS := -t atari -I src/atari
HDR := $(wildcard src/*.h src/platform-specific/*.h src/atari/*.h src/atari/*.inc) gen/config.h

SRC_C := src/main.c src/menus.c src/net.c src/play.c src/appkey.c \
	src/atari/scr.c src/atari/plat.c src/atari/input.c src/atari/nsatari.c src/atari/sound.c
SRC_S := src/atari/start.s src/atari/dsp.s src/atari/nstream.s src/atari/snd.s
OBJ   := $(patsubst %,$(B)/%.o,$(SRC_C) $(SRC_S))

all: $(R)/acro.atr

$(B)/%.c.o: %.c $(HDR)
	@mkdir -p $(dir $@)
	cl65 $(CFLAGS) -c -o $@ $<

$(B)/%.s.o: %.s $(wildcard src/atari/*.inc)
	@mkdir -p $(dir $@)
	cl65 $(AFLAGS) -c -o $@ $<

$(B)/acro.com: $(OBJ) src/atari/acro.cfg
	cl65 -t atari -C src/atari/acro.cfg -vm -m $(B)/acro.map -Ln $(B)/acro.lbl -o $@ $(OBJ) \
	  --lib-path $(FNLIB) fujinet-atari-$(FUJINET_LIB).lib
	@grep -A40 '^Segment list' $(B)/acro.map | grep -E 'CODE|RODATA|BSS|DATA|HIGH|PMGFREE' | awk '{printf "  %-10s %s-%s %s\n", $$1, $$2, $$3, $$4}'

$(R)/acro.atr: $(B)/acro.com _cache/atari/picoboot.bin
	@mkdir -p $(R) $(B)/disk
	@rm -f $@ $(B)/disk/ACRO.COM
	cp $(B)/acro.com $(B)/disk/ACRO.COM
	dir2atr -S -m -B _cache/atari/picoboot.bin $@ $(B)/disk

.PHONY: all
