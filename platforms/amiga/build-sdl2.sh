#!/usr/bin/env bash
# Build the matching OS3 development headers and sdl2.library from a local
# AmigaPorts/SDL checkout. Use the same extracted SDK as the 68k tracker.
set -euo pipefail
repo=${1:?Supply an AmigaPorts/SDL checkout with feature/AmigaOS3}
out=${2:?Supply a new output directory}
sdk=$(cd "${TOOLCHAIN_PATH:-/opt/m68k-amigaos}" && pwd)
export PATH="$sdk/bin:$PATH"
mkdir "$out"
git -C "$repo" archive f87146cac7dfed8a309aa770694516767ca8920e | tar -C "$out" -xf -
cd "$out"
# Adapt the libnix wrapper to the installed GCC and run it inside the SDK.
# build.sh otherwise launches another Docker container with hardcoded GCC 6.
export SDL_SDK="$sdk"
export SDL_GCCLIB
SDL_GCCLIB=$(dirname "$(m68k-amigaos-gcc -m68030 -noixemul -print-libgcc-file-name)")
sed -i 's|/opt/m68k-amigaos|$SDL_SDK|g
    s/^GCCLIB=.*/GCCLIB=$SDL_GCCLIB/
    /^run() {/,/^}/c\run() { sh -c "$1"; }' build.sh
# GCC 16 requires declarations for the legacy port's libc and OS functions.
sed -i 's|^CFLAGS = |CFLAGS = -include stdlib.h |' Makefile
sed -i '/#include "SDL_mutex.h"/a #include "SDL_timer.h"' src/thread/amigaos3/SDL_syssem.c
sed -i '/#include <proto\/exec.h>/a #include <clib/alib_protos.h>' src/audio/amigaos3/SDL_os3paula.c
# The upstream development build writes diagnostics to a hardcoded WORK:
# volume. Use T: so a user without that assign never sees a disk requester.
sed -i 's/WORK:OpenTTD-SDL2\//T:/g;s/WORK:/T:/g' src/SDL_log.c \
    src/audio/amigaos3/SDL_os3debug.h src/video/amigaos3/SDL_os3framebuffer.c
bash build.sh
