# build.mk -- FujiAcro for the Apple II (cc65, in the defoogi container: the
# top-level Makefile's `make apple2` runs it). One ProDOS disk that starts
# ACRO.SYSTEM.
B      := build/apple2
R      := r2r/apple2
FNLIB  := _cache/fujinet-lib/$(FUJINET_LIB)-apple2
PRODOS := _cache/apple2/PRODOS8-2.4.3.po

CFLAGS := -t apple2 -Os -Cl -O --cpu 6502 -DUSING_FUJINET_LIB=1 \
	-I src -I src/platform-specific -I src/apple2 -I gen -I $(FNLIB)
AFLAGS := -t apple2 --cpu 6502
HDR := $(wildcard src/*.h src/platform-specific/*.h src/apple2/*.h) gen/config.h

SRC_C := src/main.c src/menus.c src/net.c src/play.c src/appkey.c \
	src/apple2/scr.c src/apple2/plat.c src/apple2/input.c src/apple2/sound.c src/apple2/nstrans.c
SRC_S := src/apple2/lowlevel.s src/apple2/snd.s gen/apple2/sfx.s
OBJ   := $(patsubst %,$(B)/%.o,$(SRC_C) $(SRC_S))

all: $(R)/acro.po

$(B)/%.c.o: %.c $(HDR)
	@mkdir -p $(dir $@)
	cl65 $(CFLAGS) -c -o $@ $<

$(B)/%.s.o: %.s
	@mkdir -p $(dir $@)
	cl65 $(AFLAGS) -c -o $@ $<

$(B)/acro.sys: $(OBJ) src/apple2/acro.cfg
	cl65 -t apple2 -C src/apple2/acro.cfg -vm -m $(B)/acro.map -o $@ $(OBJ) \
	  --lib-path $(FNLIB) fujinet-apple2-$(FUJINET_LIB).lib
	@grep -A40 '^Segment list' $(B)/acro.map | grep -E '^(CODE|RODATA|DATA|ONCE|BSS2|BSS) ' | awk '{printf "  %-8s %s-%s %s\n", $$1, $$2, $$3, $$4}'

$(R)/acro.po: $(B)/acro.sys $(PRODOS)
	@mkdir -p $(R)
	@rm -f $@
	acx create -d $@ --format $(PRODOS) --prodos --size=140kb --name=ACRO
	ac -d $@ BASIC.SYSTEM
	ac -p $@ ACRO.SYSTEM SYS 0x2000 < $(B)/acro.sys
	@ac -l $@ | tail -8

.PHONY: all
