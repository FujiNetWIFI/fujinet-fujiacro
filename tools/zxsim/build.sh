#!/usr/bin/env bash
# build.sh -- tools/zxsim/zxrun against the FujiNet Go Spectrum desktop's core
# (DESKTOP, default ~/Workspace/fujinet-go-spectrum-desktop; BUILD, default its
# build-tests: `cmake --build build-tests --target zx_headless` there first).
set -euo pipefail
cd "$(dirname "$0")"
DESKTOP=${DESKTOP:-$HOME/Workspace/fujinet-go-spectrum-desktop}
BUILD=${BUILD:-$DESKTOP/build-tests}
gcc -O2 -std=gnu11 -Wall -Wno-unused-result -Wno-format-truncation -I"$DESKTOP/core/include" zxrun.c \
    "$BUILD/core/libzx_session.a" "$BUILD/core/libzx_core.a" "$BUILD/core/libfuse_core.a" \
    "$BUILD/core/libzx_libspectrum.a" -lz -lglib-2.0 -lm \
    $(pkg-config --libs sdl3 2>/dev/null || echo -lSDL3) -ldl -lpthread -o zxrun
echo "built $(pwd)/zxrun"
