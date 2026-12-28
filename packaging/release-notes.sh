#!/bin/sh
# Draft of the release notes: the section of this version in CHANGELOG.md or, if it is
# not there yet, PORT_NOTES (src/port_version.h). Edit it on GitHub if needed.
#
#   packaging/release-notes.sh [VERSION]
cd "$(dirname "$0")/.."
version=${1:-$(sed -n 's/^#define PORT_VERSION "\(.*\)"/\1/p' src/port_version.h)}
repo=https://github.com/patxetes/gng-recomp
# From its title, "## [VERSION](link)" or "## VERSION", to the next one. The links to files
# of the project are relative there; here they have to be whole
notes=$(awk -v v="$version" '
    /^## / || /^---$/ { on = 0 }
    on
    index($0, "## [" v "]") == 1 || index($0, "## " v " ") == 1 { on = 1 }' CHANGELOG.md |
    sed "s#](\([^)]*\))#](@\1)#g; s#](@\(https\{0,1\}://\)#](\1#g; s#](@#]($repo/blob/v$version/#g")
echo "## New in $version"
echo
if [ -n "$notes" ]; then
    printf '%s\n' "$notes" | sed '/./,$!d'
else
    echo "::warning::$version is not in CHANGELOG.md: the notes come from PORT_NOTES" >&2
    sed -n '/^#define PORT_NOTES/,/[^\\]$/{s/^ *"\(.*\)" *\\*$/- \1/;s/\\n$//;/^- /p;}' src/port_version.h
fi
cat <<'EOF'

## Packages

| File | For |
|---|---|
| `Linux-x64.tar.gz` | Ordinary PCs with Linux (glibc 2.34 or later) |
| `Linux-arm64.tar.gz` | ARM64 devices with Linux, like some handheld consoles |
| `Windows-x64.zip` | Windows 10 or later, 64-bit |

They are the **engine**: they have nothing of the game inside and build it from your own ROMs. Unpack
one, leave your ROM (zip or 7z) in its `roms` folder and open `gng`. More in the
[installation guide](https://github.com/patxetes/gng-recomp/blob/main/docs/INSTALL.md).
EOF
