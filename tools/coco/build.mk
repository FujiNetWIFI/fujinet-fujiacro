# build.mk -- FujiAcro for the CoCo 1/2 and the CoCo 3, both on one disk
# (CMOC, lwtools and toolshed's decb, on the host: the top-level Makefile's
# `make coco` runs it). ACRO.BIN (src/coco/launch.asm) picks the program:
# ACRO3 on a CoCo 3, else ACRO2. The lobby types RUNM"ACRO" (the disk's
# name) and never runs AUTOEXEC.BAS, which LOADMs it too.
DECB ?= $(firstword $(wildcard $(HOME)/Workspace/toolshed/build/unix/decb/decb) decb)
CMOC ?= cmoc
LIB  := _cache/fujinet-lib/coco/fujinet-lib
LIBA := $(LIB)/r2r/coco/libfujinet.coco.a
B := build/coco
R := r2r/coco

CFLAGS := -O1 -funsigned-char -fomit-frame-pointer -Wno-const -DUSING_FUJINET_LIB=1 \
	-Isrc/coco/include -Isrc -Isrc/platform-specific -Isrc/coco -Igen -I$(LIB)/include
HDR := $(wildcard src/*.h src/platform-specific/*.h src/coco/*.h src/coco/include/*.h) gen/config.h

COMMON := src/main.c src/menus.c src/net.c src/play.c src/appkey.c \
	src/coco/plat.c src/coco/input.c src/coco/sound.c src/coco/nstrans.c \
	src/coco/nsta.asm src/coco/rows.asm src/coco/snda.asm gen/coco/sfx.asm
acro2_SRC := $(COMMON) src/coco/scr2.c gen/coco/font.asm
acro3_SRC := $(COMMON) src/coco/scr3.c
acro3_FLAGS := -DCOCO3
acro2_ORG := 2800
acro3_ORG := 1800

all: $(R)/acro.dsk

define PROG_template
$(B)/$(1)/%.o: %.c $(HDR)
	@mkdir -p $$(dir $$@)
	$(CMOC) -c $(CFLAGS) $$($(1)_FLAGS) -o $$@ $$<
$(B)/$(1)/%.o: %.asm
	@mkdir -p $$(dir $$@)
	lwasm --obj $$($(1)_FLAGS) -o $$@ $$<
$(B)/$(1).bin: $$(patsubst %,$(B)/$(1)/%.o,$$(basename $$($(1)_SRC))) $(LIBA)
	$(CMOC) -o $$@ --org=$$($(1)_ORG) --limit=7A00 --intermediate $$(filter %.o,$$^) -L$(LIB)/r2r/coco -lfujinet.coco
endef
$(foreach p,acro2 acro3,$(eval $(call PROG_template,$(p))))

gen/coco/sfx.asm: tools/coco/mksfx.py tools/apple2/mksfx.py src/atari/sound.c
	@mkdir -p $(dir $@)
	python3 tools/coco/mksfx.py src/atari/sound.c $@
gen/coco/font.asm: tools/coco/mkfont.py
	@mkdir -p $(dir $@)
	python3 tools/coco/mkfont.py $@

# (the launcher ends under the CoCo 3's program)
$(B)/launch.bin: src/coco/launch.asm src/coco/chainld.asm
	@mkdir -p $(B)
	lwasm --decb -o $@ --list=$(B)/launch.lst $<
	@[ $$(stat -c %s $@) -lt 1900 ]

$(R)/acro.dsk: $(B)/launch.bin $(B)/acro2.bin $(B)/acro3.bin
	@mkdir -p $(R)
	@rm -f $@
	$(DECB) dskini $@
	printf '10 LOADM"ACRO":EXEC\n' > $(B)/autoexec.bas
	$(DECB) copy -0 -a -l -r $(B)/autoexec.bas $@,AUTOEXEC.BAS
	$(DECB) copy -b -2 -r $(B)/launch.bin $@,ACRO.BIN
	$(DECB) copy -b -2 -r $(B)/acro2.bin $@,ACRO2.BIN
	$(DECB) copy -b -2 -r $(B)/acro3.bin $@,ACRO3.BIN

.PHONY: all
