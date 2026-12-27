#!/bin/sh
# Makes the engine package: one folder with everything, compressed. It has nothing of
# the game inside, so it can be shared.
#
#   packaging/pack.sh ENGINE_DIR SYSTEM SDL2_LIB SDL2_LICENSE [OUTPUT_DIR]
#   packaging/pack.sh build/engine Linux-x64 /path/libSDL2-2.0.so.0 /path/LICENSE.txt
#   packaging/pack.sh build/win/engine Windows-x64 /path/SDL2.dll /path/LICENSE.txt
#
# A .tar.gz on Linux, where the engine has to be linked with -Wl,-rpath,'$ORIGIN/lib', and
# a .zip on Windows. STRIP is the 'strip' for another processor or system.
set -e
[ $# -ge 4 ] || { sed -n '2,10s/^# \{0,1\}//p' "$0"; exit 2; }
engine=$1 system=$2 sdl=$3 sdl_license=$4 out=${5:-build/packages}
cd "$(dirname "$0")/.."
version=$(sed -n 's/^#define PORT_VERSION "\(.*\)"/\1/p' src/port_version.h)
rev=$(sed -n 's/^TCC_REV *:= *//p' Makefile)
tinycc=${TINYCC:-build/tinycc}
name=gng-recomp-$version-$system
dir=$out/$name

[ ! -e "$dir" ] || { echo "$dir already exists: remove it first" >&2; exit 1; }
mkdir -p "$dir/lang" "$dir/licenses" "$dir/roms"
case $system in
Windows-*)
    cp "$engine/gng.exe" "$sdl" "$dir/"
    "${STRIP:-x86_64-w64-mingw32-strip}" "$dir/gng.exe"
    readme=README-windows.txt ;;
*)
    mkdir "$dir/lib"
    cp "$engine/gng" "$dir/gng"
    "${STRIP:-strip}" "$dir/gng"
    cp "$sdl" "$dir/lib/libSDL2-2.0.so.0"
    readme=README.txt ;;
esac
cp lang/*.txt "$dir/lang/"
cp packaging/recomplauncher.json "$dir/"
: > "$dir/portable.txt"
cp packaging/roms.txt "$dir/roms/PUT_YOUR_ROMS_HERE.txt"
sed -e "s/@VERSION@/$version/" -e "s/@SYSTEM@/$system/" -e "s/@TCC_REV@/$rev/" "packaging/$readme" > "$dir/README.txt"
cp LICENSE "$dir/licenses/gng-recomp-GPLv3.txt"
cp "$tinycc/COPYING" "$dir/licenses/TinyCC-LGPL.txt"
cp "$sdl_license" "$dir/licenses/SDL2-zlib.txt"
cp packaging/licenses/*.txt "$dir/licenses/"
if [ "${RECOMP_ACH:-1}" = 1 ]; then      # as in the Makefile
    ach=third_party/recomp-achievements
    cp $ach/LICENSE "$dir/licenses/Recomp-Achievements.txt"
    cp $ach/rcheevos/LICENSE "$dir/licenses/rcheevos-MIT.txt"
    cp $ach/cjson/LICENSE "$dir/licenses/cJSON-MIT.txt"
fi
chmod -R u=rwX,go=rX "$dir"

case $system in
Windows-*)
    # Notepad in older versions of Windows needs CR LF
    for f in README.txt roms/PUT_YOUR_ROMS_HERE.txt; do sed -i 's/$/\r/' "$dir/$f"; done
    (cd "$out" && zip -q -r -X "$name.zip" "$name")
    echo "$out/$name.zip" ;;
*)
    tar --owner=0 --group=0 -C "$out" -czf "$out/$name.tar.gz" "$name"
    echo "$out/$name.tar.gz" ;;
esac
