#!/bin/sh
# Run from the checkout inside amigadev/crosstools:<target>.
set -eu
target=$1
build=$2
shift 2

case "$target" in
    m68k-amigaos|ppc-amigaos|ppc-morphos)
        set -- "-DCMAKE_TOOLCHAIN_FILE=/opt/$target/lib/$target.cmake" \
            "-DTOOLCHAIN_PREFIX=$target" -DCMAKE_TRY_COMPILE_PLATFORM_VARIABLES=TOOLCHAIN_PREFIX \
            -DAMIGA_BUILD_ZLIB=ON -DAMIGA_MUI=ON -DAMIGA_MUI_OCTAMED=ON "$@"
        ;;
    x86_64-linux)
        platforms/x86_64-linux/prep.sh
        export PKG_CONFIG_PATH="/tmp/libs/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
        ;;
    *) echo "Unsupported build target $target" >&2; exit 1 ;;
esac

cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$build" --config Release --target package \
    --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-$(getconf _NPROCESSORS_ONLN)}"
