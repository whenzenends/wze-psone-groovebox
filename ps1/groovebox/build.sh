#!/bin/sh
# Build WZE Groovebox 1.0 -> build/groovebox.exe
#   ./build.sh            normal build
#   ./build.sh AUTOTEST   scripted MIDI and pad input (headless emulator tests)
set -e
cd "$(dirname "$0")"
TARGET="${PSN00BSDK_TARGET:-mipsel-none-elf}"
# always set the flags: an empty value clears a test flag left in the build cache (1.2 fix)
EXTRA="-DCMAKE_C_FLAGS="
[ -n "$1" ] && EXTRA="-DCMAKE_C_FLAGS=-D$1${2:+ -D$2}"
cmake -S . -B build -G Ninja \
	-DCMAKE_TOOLCHAIN_FILE="$PSN00BSDK_LIBS/cmake/sdk.cmake" \
	-DPSN00BSDK_TARGET="$TARGET" -DCMAKE_BUILD_TYPE=Release ${EXTRA:+"$EXTRA"}
cmake --build build
ls -l build/groovebox.exe
