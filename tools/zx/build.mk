# tools/zx/build.mk -- FujiAcro for the ZX Spectrum with the FujiNet card: one
# tape for the 48K, 128K, +2, +2A and +3 (z88dk: zcc +zx with zsdcc, z80asm).
# From the top: make zxspectrum, which runs this in the defoogi container
# unless z88dk is installed (tools/z80/z88dk).
#
# One program at 8000h, where the ULA does not take turns with it: the shared
# client on src/zxspectrum. The ROM is never called: the card's window covers
# it (card.asm). Its variables follow it, up to FB20h, where the stack's room
# begins (down from FDFDh); FDFDh is the interrupt's JP, FE00h its table.
# fujinet-lib is built with zsdcc (tools/z80/fnlib_zx.sh) by the top Makefile
# first. -SO2: z88dk's -SO3 peephole rules miscompile.
ZCC := zcc
B := build/zxspectrum
R := r2r/zxspectrum
FNLIB := build/fnlib-zx
ORG := 0x8000
STACK := 0xFDFD
STACK_LOW := 0xFB20

TARGET := +zx
CFLAGS := $(TARGET) -compiler=sdcc -SO2 -DUSING_FUJINET_LIB=1 -DPLAT_IS_ZX -DZX_STACK_LOW=$(STACK_LOW) \
	-Isrc -Isrc/platform-specific -Igen -Isrc/zxspectrum -I$(FNLIB)/include $(XFLAGS)
LDFLAGS := $(TARGET) -compiler=sdcc -m \
	-pragma-define:CRT_ORG_CODE=$(ORG) -pragma-define:REGISTER_SP=$(STACK) \
	-pragma-define:CRT_ENABLE_STDIO=0 -pragma-define:CLIB_FOPEN_MAX=0 \
	-pragma-define:CLIB_OPEN_MAX=0 -pragma-define:CRT_ENABLE_EIDI=1 \
	-pragma-define:CRT_INITIALIZE_BSS=1 -pragma-redirect:fputc_cons=l_ret
HDRS := $(wildcard src/*.h src/platform-specific/*.h src/zxspectrum/*.h) gen/config.h gen/zxspectrum/snd.inc
SRC := src/main.c src/menus.c src/appkey.c src/net.c src/play.c \
	src/zxspectrum/plat.c src/zxspectrum/input.c src/zxspectrum/nstrans.c src/zxspectrum/scr.c \
	src/zxspectrum/card.asm src/zxspectrum/isr.asm src/zxspectrum/keys.asm src/zxspectrum/nsta.asm \
	src/zxspectrum/row.asm src/zxspectrum/snd.asm gen/zxspectrum/font.asm
OBJ := $(patsubst %,$(B)/%.o,$(basename $(SRC)))

all: $(R)/acro.tap

$(B)/%.o: %.c $(HDRS)
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: %.asm $(HDRS)
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -Ca-Igen/zxspectrum -c -o $@ $<

$(B)/acro.bin: $(OBJ) $(FNLIB)/fujinet-zxspectrum.lib
	$(ZCC) $(LDFLAGS) -o $@ $(OBJ) -L$(FNLIB) -lfujinet-zxspectrum

$(R)/acro.tap: $(B)/acro.bin tools/zx/mktap.py
	@mkdir -p $(R)
	python3 tools/zx/mktap.py $(B)/acro.bin $(B)/acro.map $@ --start $(ORG) --top $(STACK_LOW)

# zsdcc may lose a compare's left side (tools/adam/subscan.py)
scan:
	@mkdir -p $(B)/asm
	for f in $(filter %.c,$(SRC)); do $(ZCC) $(CFLAGS) -a -o $(B)/asm/$$(basename $$f .c).asm $$f; done
	python3 tools/adam/subscan.py $(B)/asm/*.asm

.PHONY: all scan
