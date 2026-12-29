# build.mk -- FujiAcro for MS-DOS (the top-level Makefile's `make msdos`
# runs it in the defoogi container): one program, ACRO.EXE, with Open Watcom
# (small model, 8086 instructions), on a 360K disk with no DOS on it.
#
# Knobs: XFLAGS (the C's; -DFB_LIB_ONLY: every call through INT F5h, as with
# the FujiNet card's ROM; -DBENCH: src/msdos/bench.c), B and OUT (other folders for such a build).
FUJINET_LIB ?= 5.1.0
FNLIB := _cache/fujinet-lib/$(FUJINET_LIB)-msdos
B := build/msdos
OUT := r2r/msdos

# (-fr: no .err file beside each warning)
CFLAGS := -zq -ms -os -s -zp1 -0 -bt=dos -w3 -fr -D__MSDOS__ -i=src -i=src/platform-specific \
	-i=gen -i=src/msdos -i=$(FNLIB) $(XFLAGS)
HDR := $(wildcard src/*.h src/platform-specific/*.h src/msdos/*.h) gen/config.h
SRC := src/main.c src/menus.c src/appkey.c src/net.c src/play.c \
	$(wildcard src/msdos/*.c src/msdos/*.asm) gen/msdos/sfx.c
OBJ := $(patsubst %,$(B)/%.o,$(SRC))

all: $(OUT)/acro.img

gen/msdos/sfx.c: tools/msdos/mksfx.py tools/apple2/mksfx.py src/atari/sound.c
	@mkdir -p $(dir $@)
	python3 $< src/atari/sound.c $@

$(B)/%.c.o: %.c $(HDR)
	@mkdir -p $(dir $@)
	wcc $(CFLAGS) -fo=$@ $<
$(B)/%.asm.o: %.asm
	@mkdir -p $(dir $@)
	wasm -zq -0 -fo=$@ $<

$(B)/acro.exe: $(OBJ)
	wlink option quiet system dos option map=$(B)/acro.map option stack=4096 \
	    disable 1014 name $@ file {$^} libpath $(FNLIB) library fujinet-msdos-$(FUJINET_LIB).lib

$(OUT)/acro.img: $(B)/acro.exe
	@mkdir -p $(OUT)
	printf '@ECHO OFF\r\nACRO\r\n' > $(B)/autoexec.bat
	mformat -C -f 360 -v ACRO -i $@.new ::
	mcopy -i $@.new $(B)/acro.exe ::ACRO.EXE
	mcopy -i $@.new $(B)/autoexec.bat ::AUTOEXEC.BAT
	mv $@.new $@

.PHONY: all
