#!/bin/sh
# Builds the engine for Windows x64 from Linux, with mingw-w64, and makes the package.
#
#   packaging/build-windows.sh      result in build/packages/
#
# To test it: python3 tests/engine_selftest.py build/win/engine/gng_headless.exe wine
set -e
cd "$(dirname "$0")/.."
. packaging/sdl2.sh
sdl2_get "SDL2-devel-$SDL2_VERSION-mingw.tar.gz" "$SDL2_MINGW_SHA256"
sdl=$PWD/build/sdl2/SDL2-$SDL2_VERSION
make -j "$(nproc)" WIN=1 SDL2_MINGW="$sdl/x86_64-w64-mingw32" engine
packaging/pack.sh build/win/engine Windows-x64 "$sdl/x86_64-w64-mingw32/bin/SDL2.dll" "$sdl/LICENSE.txt"
