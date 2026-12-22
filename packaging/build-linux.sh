#!/bin/sh
# Builds SDL2 and the engine for this computer's processor, tests it and makes the
# package. GitHub Actions runs it inside Ubuntu 22.04, so that it works on systems with
# glibc 2.34 or later. The packages it needs are in .github/workflows/packages.yml.
#
#   packaging/build-linux.sh        result in build/packages/
set -e
cd "$(dirname "$0")/.."
. packaging/sdl2.sh
jobs=$(nproc)
case $(uname -m) in
x86_64)  system=Linux-x64 ;;
aarch64) system=Linux-arm64 ;;
*) echo "No package for $(uname -m)" >&2; exit 1 ;;
esac

root=$PWD
sdl=$root/build/sdl2/linux
if [ ! -e "$sdl/lib/libSDL2-2.0.so.0" ]; then
    sdl2_get "SDL2-$SDL2_VERSION.tar.gz" "$SDL2_SOURCE_SHA256"
    cmake -S "build/sdl2/SDL2-$SDL2_VERSION" -B build/sdl2/cmake -DCMAKE_BUILD_TYPE=Release \
          -DSDL_STATIC=OFF -DSDL_TEST=OFF -DCMAKE_INSTALL_PREFIX="$sdl" -DCMAKE_INSTALL_LIBDIR=lib
    cmake --build build/sdl2/cmake -j "$jobs"
    cmake --install build/sdl2/cmake
fi
# SDL leaves out, without complaining, what it finds no headers for
for d in VIDEO_DRIVER_X11 VIDEO_DRIVER_WAYLAND VIDEO_DRIVER_KMSDRM VIDEO_RENDER_OGL VIDEO_RENDER_OGL_ES2 \
         AUDIO_DRIVER_PULSEAUDIO AUDIO_DRIVER_PIPEWIRE AUDIO_DRIVER_ALSA JOYSTICK_LINUX JOYSTICK_HIDAPI; do
    grep -q "^#define SDL_$d 1" "$sdl/include/SDL2/SDL_config.h" || { echo "SDL2 has no $d" >&2; exit 1; }
done

make -j "$jobs" SDL_CFLAGS="-I$sdl/include/SDL2" SDL_LIBS="-L$sdl/lib -lSDL2 -Wl,-rpath,'\$\$ORIGIN/lib'" engine
python3 tests/engine_selftest.py build/engine/gng_headless

# As in the "system" part of recomplauncher.json
newest=$(objdump -T build/engine/gng "$sdl/lib/libSDL2-2.0.so.0" | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1)
echo "Newest glibc needed: $newest"
[ "$(printf '%s\nGLIBC_2.34\n' "$newest" | sort -V | tail -1)" = GLIBC_2.34 ] || {
    echo "Too new for older systems: build it inside Ubuntu 22.04" >&2
    [ -n "$ANY_GLIBC" ] || exit 1
}

packaging/pack.sh build/engine "$system" "$sdl/lib/libSDL2-2.0.so.0" "build/sdl2/SDL2-$SDL2_VERSION/LICENSE.txt"
