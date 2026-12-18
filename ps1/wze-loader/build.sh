#!/bin/sh
# Build the WZE loader -> build/wzeloader.exe
set -e
cd "$(dirname "$0")"
TARGET="${PSN00BSDK_TARGET:-mipsel-none-elf}"
EXTRA=""
[ -n "$1" ] && EXTRA="-DCMAKE_C_FLAGS=-D$1"
cmake -S . -B build -G Ninja \
	-DCMAKE_TOOLCHAIN_FILE="$PSN00BSDK_LIBS/cmake/sdk.cmake" \
	-DPSN00BSDK_TARGET="$TARGET" -DCMAKE_BUILD_TYPE=Release ${EXTRA:+"$EXTRA"}
cmake --build build
ls -l build/wzeloader.exe
