# tools/h89/build.mk -- FujiAcro for the Heathkit H89 (z88dk: zcc with zsdcc,
# z80asm). From the top: make h89, which runs this for each system in the
# defoogi container unless z88dk is installed (tools/z80/z88dk).
#
#   make -f tools/h89/build.mk OS=cpm     r2r/h89-cpm/acro.h8d  (CP/M 2.2.04: ACRO.COM)
#   make -f tools/h89/build.mk OS=hdos    r2r/h89-hdos/acro.h8d (HDOS 2.0: ACRO.ABS)
#
# The shared client on src/h89. fujinet-lib (build/fnlib-h89,
# tools/z80/fnlib_h89.sh) opens, closes and reads the appkeys; the bus call
# under it is fbport.c's. The variables and a stack must end under D806H
# (CP/M, a 62K system) and D090H (HDOS with FN: loaded): h89check.py says how
# close.
#   HDOS: the program at H89_HDOS_ORG, its stack under it from 2280H, the
#   variables after the image, out of the file (src/h89/tpa.asm).
# -SO2: z88dk's -SO3 peephole rules miscompile.

OS ?= cpm
ZCC := zcc
B := build/h89-$(OS)
R := r2r/h89-$(OS)
FNLIB := build/fnlib-h89
NAME := acro

ZOPT ?= -SO2
COMMON := -compiler=sdcc $(ZOPT) -DUSING_FUJINET_LIB=1 -D__H89__
INC := -Isrc -Isrc/platform-specific -Igen -Isrc/h89 -I$(FNLIB)/include
COMMON += $(XFLAGS)
ASX :=
LDCOMMON := -compiler=sdcc -m -create-app -pragma-define:CRT_ENABLE_STDIO=0 \
	-pragma-define:CLIB_FOPEN_MAX=0 -pragma-define:CLIB_OPEN_MAX=0 -pragma-define:CRT_ENABLE_COMMANDLINE=0
ifeq ($(OS),cpm)
  TARGET := +cpm
  LDFLAGS := $(TARGET) $(LDCOMMON) -pragma-define:CRT_INITIALIZE_BSS=1 -pragma-define:noprotectmsdos=1
  EXT := com
  TOP := 0xD806
else
  TARGET := +hdos -startup=3 -Cz--abs -pragma-define:CLIB_DISABLE_FGETS_CURSOR=1
  H89_HDOS_ORG := 0x2480
  LDFLAGS := $(TARGET) $(LDCOMMON) -pragma-define:CRT_ORG_CODE=$(H89_HDOS_ORG) \
	-pragma-define:REGISTER_SP=$(shell printf '0x%X' $$(($(H89_HDOS_ORG) - 2))) \
	-pragma-define:CLIB_EXIT_STACK_SIZE=0 -pragma-define:CRT_INITIALIZE_BSS=0 -pragma-define:CRT_TRIM_BSS=1
  ASX += -Ca-DH89_HDOS
  EXT := abs
  TOP := 0xD090
endif
CFLAGS := $(TARGET) $(COMMON) $(INC)

SRC := src/main.c src/menus.c src/appkey.c src/net.c src/play.c \
	src/h89/plat.c src/h89/input.c src/h89/nstrans.c src/h89/fbport.c src/h89/scr.c \
	src/h89/sound.c src/h89/h19.c \
	src/h89/h89io.asm src/h89/nsfast.asm src/h89/tpa.asm src/h89/h19row.asm
OBJ := $(patsubst %,$(B)/%.o,$(basename $(SRC)))
HDRS := $(wildcard src/*.h src/platform-specific/*.h src/h89/*.h) gen/config.h
FLAGS := $(B)/flags
.DEFAULT_GOAL := all

all: $(R)/$(NAME).h8d

# the flags, kept: when they change (XFLAGS), everything builds again
$(FLAGS): FORCE
	@mkdir -p $(B)
	@echo '$(CFLAGS) $(ASX)' | cmp -s - $@ || echo '$(CFLAGS) $(ASX)' > $@

$(B)/%.o: %.c $(HDRS) $(FLAGS)
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: %.asm $(FLAGS) $(wildcard src/h89/*.inc)
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) $(ASX) -Ca-Isrc/h89 -Ca-Isrc -c -o $@ $<

# the link: the image (and its map) come out at $(R)/$(NAME).$(EXT)
$(R)/$(NAME).$(EXT): $(OBJ) $(FNLIB)/fujinet-h89.lib tools/h89/h89check.py
	@mkdir -p $(R)
	$(ZCC) $(LDFLAGS) -o $(R)/$(NAME).bin $(OBJ) -L$(FNLIB) -lfujinet-h89
	@for e in COM ABS; do test -f $(R)/ACRO.$$e && mv -f $(R)/ACRO.$$e $(R)/$(NAME).`echo $$e | tr A-Z a-z`; done; true
	@test -f $@ || { echo "build.mk: no $@ from appmake"; exit 1; }
	python3 tools/h89/h89check.py $(R)/$(NAME) --os $(OS) --top $(TOP)

# the disk: a 100K H17 image with the program on it (appmake's directory
# entries put right: tools/h89/cpm-dir-fixup.py, hdos-dir-fixup.py)
ifeq ($(OS),cpm)
$(R)/$(NAME).h8d: $(R)/$(NAME).com tools/h89/cpm-dir-fixup.py
	@mkdir -p $(B)/disk
	cp $(R)/$(NAME).com $(B)/disk/ACRO.COM
	cd $(B)/disk && rm -f disk && z88dk-appmake +cpmdisk -f hz89 --container raw --no-com-file -b ACRO.COM -o disk
	python3 -I tools/h89/cpm-dir-fixup.py $(B)/disk/disk
	mv $(B)/disk/disk $@
else
$(R)/$(NAME).h8d: $(R)/$(NAME).abs tools/h89/hdos-dir-fixup.py
	@mkdir -p $(B)/disk
	cp $(R)/$(NAME).abs $(B)/disk/disk.bin
	cd $(B)/disk && rm -f disk.h8d && z88dk-appmake +hdos --dumb -b disk.bin -o ACRO.ABS
	python3 -I tools/h89/hdos-dir-fixup.py $(B)/disk/disk.h8d ACRO.ABS $(B)/disk/disk.bin
	mv $(B)/disk/disk.h8d $@
endif

# zsdcc may lose a compare's left side (tools/adam/subscan.py)
scan:
	@mkdir -p $(B)/asm
	for f in $(filter %.c,$(SRC)); do $(ZCC) $(CFLAGS) -a -o $(B)/asm/$$(basename $$f .c).asm $$f; done
	python3 tools/adam/subscan.py $(B)/asm/*.asm

.PHONY: all scan FORCE
FORCE:
