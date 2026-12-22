#!/bin/sh
# Draft of the release notes, from PORT_NOTES (src/port_version.h). Edit it on GitHub.
cd "$(dirname "$0")/.."
version=$(sed -n 's/^#define PORT_VERSION "\(.*\)"/\1/p' src/port_version.h)
echo "## New in $version"
echo
sed -n '/^#define PORT_NOTES/,/[^\\]$/{s/^ *"\(.*\)" *\\*$/- \1/;s/\\n$//;/^- /p;}' src/port_version.h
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
