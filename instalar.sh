#!/usr/bin/env bash
# instalar.sh - Asistente para instalar gng-recomp en el sistema.
#
# Copia el juego ya compilado (el ejecutable y los datos que 'make' sacó de
# tus ROMs), crea la entrada en el menú de aplicaciones y deja un
# desinstalar.sh. Después no hacen falta ni las ROMs ni la carpeta del
# proyecto.
#
# Lo instalado lleva dentro el código y los gráficos del juego: es para tu
# uso, no lo compartas. Quien lo quiera, que compile con sus propias ROMs.
#
# Uso: ./instalar.sh            (pregunta)
#      ./instalar.sh --usuario  (sin preguntas: solo para tu usuario)
set -euo pipefail
cd "$(dirname "$0")"

say()  { printf '%s\n' "$*"; }
fail() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
ask()  { local r; read -r -p "$1 " r || true; printf '%s' "$r"; }

if [[ "$(uname -s)" == Darwin ]]; then
    say "En macOS no hace falta instalar: juega con ./build/gng desde la carpeta del"
    say "proyecto (ver docs/INSTALL.es.md, apartado macOS)."
    exit 0
fi

say "== Instalar gng-recomp =="
say

# 1. ¿Está compilado?
if [[ ! -x build/gng ]] || ! ls build/data/*/maincpu.bin >/dev/null 2>&1; then
    say "El juego no está compilado todavía."
    if [[ "${1:-}" == "--usuario" ]] || [[ "$(ask '¿Lo compilo ahora con make? [S/n]')" != [nN]* ]]; then
        make -j"$(nproc)" || fail "la compilación ha fallado (mira el README)"
    else
        fail "compílalo con 'make' y vuelve a ejecutar ./instalar.sh"
    fi
fi
# solo las versiones que lleva el ejecutable (build/versions.c), no restos viejos
versions=""
for v in $(grep -o '{ *"[a-z0-9]*"' build/versions.c | tr -dc 'a-z0-9\n'); do
    [[ -f build/data/$v/maincpu.bin && -f build/data/$v/audiocpu.bin && -f build/data/$v/gfx.bin ]] && versions+="$v "
done
[[ -n "$versions" ]] || fail "no encuentro los datos de ninguna versión en build/data"
say "Versiones que se instalan: $versions"
say

# 2. ¿Dónde?
mode=usuario
if [[ "${1:-}" != "--usuario" ]]; then
    say "¿Para quién?"
    say "  1) Solo para mí  (~/.local, sin contraseña)  [por defecto]"
    say "  2) Para todos los usuarios del equipo  (/usr/local, pide sudo)"
    [[ "$(ask 'Elige 1 o 2:')" == 2 ]] && mode=todos
fi
if [[ $mode == todos ]]; then
    prefix=/usr/local
    SUDO=sudo
else
    prefix="$HOME/.local"
    SUDO=
fi
bindir="$prefix/bin"
share="$prefix/share/gng-recomp"
appdir="$prefix/share/applications"
icondir="$prefix/share/icons/hicolor/scalable/apps"

# 3. Pantalla de carga (opcional; es por usuario, en la carpeta de configuración)
cfgdir="${XDG_CONFIG_HOME:-$HOME/.config}/gng-recomp"
img=""
if [[ "${1:-}" != "--usuario" ]]; then
    say
    say "Pantalla de carga personalizada (opcional): un PNG de cualquier tamaño;"
    say "lo ideal es 256x224 (o 342x224 si juegas en 16:9)."
    img=$(ask "Ruta del PNG (Enter para no poner ninguna):")
    img="${img/#\~/$HOME}"
    img="${img%\"}"; img="${img#\"}"; img="${img%\'}"; img="${img#\'}"
    if [[ -n "$img" ]]; then
        [[ -f "$img" ]] || fail "no encuentro $img"
        head -c 8 "$img" | od -An -tx1 | tr -d ' \n' | grep -q '^89504e470d0a1a0a$' \
            || fail "$img no es un PNG"
    fi
fi

# 4. Copiar
say
say "Instalando en $prefix ..."
$SUDO mkdir -p "$bindir" "$share" "$appdir" "$icondir"
$SUDO install -m 755 build/gng "$bindir/gng-recomp"
$SUDO rm -rf "$share/data"
$SUDO mkdir -p "$share/data"
for v in $versions; do
    $SUDO mkdir -p "$share/data/$v"
    $SUDO install -m 644 build/data/"$v"/*.bin "$share/data/$v/"
done
$SUDO install -m 644 tools/gng-recomp.svg "$icondir/gng-recomp.svg"
$SUDO mkdir -p "$share/lang"
$SUDO install -m 644 lang/*.txt "$share/lang/"

tmp=$(mktemp)
cat > "$tmp" <<EOF
[Desktop Entry]
Type=Application
Name=Ghosts'n Goblins (recomp)
GenericName=Arcade
Comment=Port nativo de la recreativa (recompilación del 6809)
Exec=$bindir/gng-recomp
Icon=gng-recomp
Terminal=false
Categories=Game;ArcadeGame;
Keywords=arcade;ghosts;goblins;makaimura;
EOF
$SUDO install -m 644 "$tmp" "$appdir/gng-recomp.desktop"

cat > "$tmp" <<EOF
#!/usr/bin/env bash
# Desinstala gng-recomp (lo instalado en $prefix). Tu configuración y tus
# puntuaciones ($cfgdir) no se tocan; bórralas a mano si quieres.
set -e
$SUDO rm -f "$bindir/gng-recomp" "$appdir/gng-recomp.desktop" "$icondir/gng-recomp.svg"
$SUDO rm -rf "$share"
command -v update-desktop-database >/dev/null && $SUDO update-desktop-database -q "$appdir" 2>/dev/null || true
echo "gng-recomp desinstalado. Tu configuración y puntuaciones siguen en $cfgdir"
EOF
$SUDO install -m 755 "$tmp" "$share/desinstalar.sh"
rm -f "$tmp"

if [[ -n "$img" ]]; then
    mkdir -p "$cfgdir"
    cp "$img" "$cfgdir/pantalla_carga.png"
    say "Pantalla de carga: $cfgdir/pantalla_carga.png"
fi

command -v update-desktop-database >/dev/null && $SUDO update-desktop-database -q "$appdir" 2>/dev/null || true
command -v gtk-update-icon-cache >/dev/null && $SUDO gtk-update-icon-cache -q "$prefix/share/icons/hicolor" 2>/dev/null || true

say
say "Hecho. Lo tienes en el menú de aplicaciones (Juegos) como \"Ghosts'n Goblins (recomp)\"."
say "Desde la terminal: $bindir/gng-recomp"
case ":$PATH:" in *":$bindir:"*) ;; *) say "(Para escribir solo 'gng-recomp', añade $bindir al PATH.)";; esac
say "Para desinstalar: $share/desinstalar.sh"
