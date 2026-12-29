# build.mk -- FujiAcro for the Coleco Adam (z88dk: zcc with zsdcc, z80asm).
# The top-level Makefile's `make adam` runs it, in the defoogi container
# unless z88dk is installed (tools/z80/z88dk).
#
# One program: z88dk's bootstrap in block 0 loads it to 0000h. r2r/adam gets
# it as a data pack (acro.ddp) and a disk (acro.dsk). fujinet-lib is built
# with zsdcc (tools/z80/fnlib_adam.sh) by the top Makefile first. -SO2: z88dk's
# -SO3 peephole rules miscompile.
ZCC := zcc
B := build/adam
R := r2r/adam
FNLIB := build/fnlib-adam

TARGET := +coleco -subtype=adam -compiler=sdcc
CFLAGS := $(TARGET) -SO2 -DUSING_FUJINET_LIB=1 -DPLAT_IS_ADAM -Isrc -Isrc/platform-specific -Igen \
	-Isrc/adam -I$(FNLIB)/include $(XFLAGS)
# the NMI is ours (tms.asm); z88dk's screen set-up, console and stdio left out
LDFLAGS := $(TARGET) -m -create-app \
	-pragma-define:CRT_ENABLE_NMI=2 -pragma-define:CRT_INITIALIZE_BSS=1 \
	-pragma-define:CRT_ENABLE_STDIO=0 -pragma-define:CLIB_DEFAULT_SCREEN_MODE=-1 \
	-pragma-define:CLIB_EXIT_SCREEN_MODE=-1 -pragma-redirect:fputc_cons=l_ret
HDRS := $(wildcard src/*.h src/platform-specific/*.h src/adam/*.h) gen/config.h gen/adam/snd.inc
SRC := src/main.c src/menus.c src/appkey.c src/net.c src/play.c \
	src/adam/plat.c src/adam/input.c src/adam/nstrans.c src/adam/scr.c \
	src/adam/eoscall.asm src/adam/tms.asm src/adam/snd.asm gen/adam/font.asm
OBJ := $(patsubst %,$(B)/%.o,$(basename $(SRC)))

all: $(R)/acro.ddp

$(B)/%.o: %.c $(HDRS)
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: %.asm $(HDRS)
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -Ca-Igen/adam -c -o $@ $<

$(B)/acro.ddp: $(OBJ) $(FNLIB)/fujinet-adam.lib
	$(ZCC) $(LDFLAGS) -o $(B)/acro.bin $(OBJ) -L$(FNLIB) -lfujinet-adam
	rm -f $(B)/acro_BOOTSTRAP.bin
	@test -f $@ || { echo "build.mk: no $@ from appmake"; exit 1; }

$(R)/acro.ddp: $(B)/acro.ddp tools/adam/mkimage.py
	python3 tools/adam/mkimage.py $(B) $(R)

# zsdcc may lose a compare's left side (tools/adam/subscan.py)
scan:
	@mkdir -p $(B)/asm
	for f in $(filter %.c,$(SRC)); do $(ZCC) $(CFLAGS) -a -o $(B)/asm/$$(basename $$f .c).asm $$f; done
	python3 tools/adam/subscan.py $(B)/asm/*.asm

.PHONY: all scan
