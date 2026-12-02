#!/usr/bin/env bash
# probar_distros.sh - Comprueba que el proyecto compila y funciona en otras
# distribuciones, cada una en un contenedor desechable (podman o docker).
#
#     tools/probar_distros.sh                 # Debian, Ubuntu y Fedora
#     tools/probar_distros.sh fedora arch     # solo esas
#
# En cada contenedor: instala SOLO los paquetes que dice el README, copia el
# proyecto (sin build/ ni out/, como un git clone), compila con tus ROMs,
# pasa la prueba de RAM contra MAME y prueba instalar.sh. El proyecto se monta
# en modo solo lectura: no se modifica nada, y las ROMs no salen del equipo.
# Los registros quedan en out/distros/.
#
# Necesita podman (Arch/EndeavourOS: sudo pacman -S podman) o docker.
set -uo pipefail
cd "$(dirname "$0")/.."

if command -v podman >/dev/null; then eng=podman
elif command -v docker >/dev/null; then eng=docker
else
    echo "Hace falta podman o docker. En Arch/EndeavourOS: sudo pacman -S podman" >&2
    exit 1
fi
ls roms/*.zip >/dev/null 2>&1 || { echo "No hay ROMs en roms/" >&2; exit 1; }

# imagen y paquetes de cada distribución (los mismos que el README)
image_of() {
    case $1 in
        debian) echo docker.io/library/debian:stable ;;
        ubuntu) echo docker.io/library/ubuntu:24.04 ;;
        fedora) echo registry.fedoraproject.org/fedora:latest ;;
        arch)   echo docker.io/library/archlinux:latest ;;
        *) return 1 ;;
    esac
}
packages_of() {
    case $1 in
        debian|ubuntu) echo "export DEBIAN_FRONTEND=noninteractive; apt-get update -q && apt-get install -y -q build-essential git python3 python3-numpy python3-pil libsdl2-dev" ;;
        fedora) echo "dnf install -y -q gcc make git python3 python3-numpy python3-pillow SDL2-devel" ;;
        arch)   echo "pacman -Syu --noconfirm --needed base-devel git python python-numpy python-pillow sdl2" ;;
    esac
}

distros=("$@")
[[ ${#distros[@]} -gt 0 ]] || distros=(debian ubuntu fedora)
mkdir -p out/distros
declare -A result

for d in "${distros[@]}"; do
    img=$(image_of "$d") || { echo "No conozco la distribución '$d' (debian, ubuntu, fedora, arch)"; continue; }
    log="out/distros/$d.log"
    echo "== $d ($img) ..."
    t0=$(date +%s)
    $eng run --rm --security-opt label=disable \
        -v "$PWD":/src:ro \
        "$img" bash -c "$(packages_of "$d") > /tmp/paquetes.log 2>&1 || { tail -20 /tmp/paquetes.log; echo 'RESULTADO FALLO instalar los paquetes del README'; exit 1; }
                        bash /src/tools/prueba_compilacion.sh /src /tmp/trabajo" > "$log" 2>&1
    rc=$?
    secs=$(( $(date +%s) - t0 ))
    grep '^RESULTADO' "$log" | sed 's/^RESULTADO /   /'
    if [[ $rc == 0 ]]; then result[$d]="bien ($secs s)"; else result[$d]="FALLA ($secs s, mira $log)"; fi
done

echo
echo "== Resumen"
for d in "${distros[@]}"; do [[ -n "${result[$d]:-}" ]] && printf '  %-7s %s\n' "$d" "${result[$d]}"; done
