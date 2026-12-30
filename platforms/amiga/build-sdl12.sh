#!/usr/bin/env bash
# Build the AmigaPorts SDL 1.2 CGX driver against the same newlib as the tracker.
set -euo pipefail
repo=${1:?Supply an AmigaPorts/SDL-1.2 checkout}
out=${2:?Supply a new output directory}
sdk=${TOOLCHAIN_PATH:-/opt/m68k-amigaos}
export PATH="$sdk/bin:$PATH"
mkdir "$out"
out=$(cd "$out" && pwd)
src="$out/source"
mkdir "$src"
git -C "$repo" archive 4335d2325863f5351eaf614ec0bd1db61008e388 | tar -C "$src" -xf -
sed -i 's/^get_git_tag(GIT_TAG)/set(GIT_TAG 1.2.16)/' "$src/CMakeLists.txt"
sed -i 's/struct Library \*TimerBase/struct Device *TimerBase/;s/(struct Library \*)TimerIO_2/(struct Device *)TimerIO_2/' "$src/src/timer/amigaos/SDL_systimer.c"

# SDL starts with an empty pixel format on a planar Workbench. Pick a real
# CGX depth. On RGB16PC, swap bytes within each pixel and preserve pixel order.
cgx="$src/src/video/cybergfx"
sed -i 's/bpp = vformat->BitsPerPixel;/bpp = vformat->BitsPerPixel ? vformat->BitsPerPixel : 16;/' "$cgx/SDL_cgxvideo.c"
sed -i '/^Uint32 SDL_Swap2x16_b/,/^}/s/^\s*x = (x >> 24).*/\tx = ((x \& 0xff00ff00u) >> 8) | ((x \& 0x00ff00ffu) << 8);/
 /void bcopy_swap2/,/^}/ {
 s/UWORD \*s, \*d;/UWORD *tailSrc = (UWORD *)s, *tailDst = (UWORD *)d;/
 /UWORD \*tailSrc/,/while ( size > 0 )/ {
 /s = src;/d
 /d = dst;/d
 s/\*d = SDL_Swap16(\*s);/*tailDst = SDL_Swap16(*tailSrc);/
 s/s++;/tailSrc++;/
 s/d++;/tailDst++;/
 }
 }' "$cgx/SDL_cgximage.c"

# SDL defines its own Amiga library bases. Keep them private to SDL.
flags="-DGfxBase=SDLGfxBase -DIntuitionBase=SDLIntuitionBase -DCyberGfxBase=SDLCyberGfxBase -DKeymapBase=SDLKeymapBase -DTimerBase=SDLTimerBase"
flags+=" -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -Wno-error=implicit-int -Wno-error=return-mismatch"
cmake -S "$src" -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$sdk/lib/m68k-amigaos.cmake" \
    -DTOOLCHAIN_PATH="$sdk" -DTOOLCHAIN_PREFIX=m68k-amigaos \
    '-DCMAKE_TRY_COMPILE_PLATFORM_VARIABLES=TOOLCHAIN_PATH;TOOLCHAIN_PREFIX' \
    -DM68K_CPU="${M68K_CPU:-68040}" -DM68K_FPU="${M68K_FPU:-hard}" \
    -DM68K_CRT=newlib -DAPOLLOBLIT=OFF -DM68K_CFLAGS="$flags"
cmake --build "$out"
