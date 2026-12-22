#!/bin/sh
# Makes the engine package for Linux: one folder with everything, as .tar.gz.
# It has nothing of the game inside, so it can be shared.
#
#   packaging/pack.sh ENGINE_DIR SYSTEM SDL2_LIB SDL2_LICENSE [OUTPUT_DIR]
#   packaging/pack.sh build/engine Linux-x64 /path/libSDL2-2.0.so.0 /path/LICENSE.txt
#
# The engine has to be linked with -Wl,-rpath,'$ORIGIN/lib' (see docs/DEVELOPMENT.md).
set -e
[ $# -ge 4 ] || { sed -n '2,8s/^# \{0,1\}//p' "$0"; exit 2; }
engine=$1 system=$2 sdl=$3 sdl_license=$4 out=${5:-build/packages}
cd "$(dirname "$0")/.."
version=$(sed -n 's/^#define PORT_VERSION "\(.*\)"/\1/p' src/port_version.h)
rev=$(sed -n 's/^TCC_REV *:= *//p' Makefile)
tinycc=${TINYCC:-build/tinycc}
name=gng-recomp-$version-$system
dir=$out/$name

[ ! -e "$dir" ] || { echo "$dir already exists: remove it first" >&2; exit 1; }
mkdir -p "$dir/lib" "$dir/lang" "$dir/licenses" "$dir/roms"
cp "$engine/gng" "$dir/gng"
"${STRIP:-strip}" "$dir/gng"
cp "$sdl" "$dir/lib/libSDL2-2.0.so.0"
cp lang/*.txt "$dir/lang/"
cp packaging/recomplauncher.json "$dir/"
: > "$dir/portable.txt"
cp packaging/roms.txt "$dir/roms/PUT_YOUR_ROMS_HERE.txt"
sed -e "s/@VERSION@/$version/" -e "s/@SYSTEM@/$system/" -e "s/@TCC_REV@/$rev/" packaging/README.txt > "$dir/README.txt"
cp LICENSE "$dir/licenses/gng-recomp-GPLv3.txt"
cp "$tinycc/COPYING" "$dir/licenses/TinyCC-LGPL.txt"
cp "$sdl_license" "$dir/licenses/SDL2-zlib.txt"
cp packaging/licenses/*.txt "$dir/licenses/"
chmod -R u=rwX,go=rX "$dir"
tar --owner=0 --group=0 -C "$out" -czf "$out/$name.tar.gz" "$name"
echo "$out/$name.tar.gz"
