# The SDL2 that goes in the packages (read by build-linux.sh and build-windows.sh).
# To change the version, change the checksums too: sha256sum of the files in
# https://github.com/libsdl-org/SDL/releases
SDL2_VERSION=2.32.10
SDL2_SOURCE_SHA256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
SDL2_MINGW_SHA256=83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2

# sdl2_get FILE SHA256: download it to build/sdl2, check it and unpack it
sdl2_get() {
    mkdir -p build/sdl2
    [ -e "build/sdl2/$1" ] || curl -fsSL --retry 3 -o "build/sdl2/$1" \
        "https://github.com/libsdl-org/SDL/releases/download/release-$SDL2_VERSION/$1"
    echo "$2  build/sdl2/$1" | sha256sum -c - || { rm -f "build/sdl2/$1"; exit 1; }
    tar xzf "build/sdl2/$1" -C build/sdl2
}
