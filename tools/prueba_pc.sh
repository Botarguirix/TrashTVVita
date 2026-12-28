#!/bin/bash
# Pasa una prueba en PC sin tocar la carpeta del juego. Uso: prueba_pc.sh <carpeta de salida> <cuadros> <fotos> [guion] [opciones...]
D=$1 N=$2 F=$3 G=$4; shift 4 || shift $#
export PATH="$PATH:/c/msys64/ucrt64/bin"
mkdir -p "$D/fotos" "$D/partida/TrashTVSaves"
[ -f "$D/partida/TrashTVSaves/Options" ] || printf '1355\r\n768\r\nTrue\r\nFalse\r\n100\r\n100\r\nTrue\r\n' > "$D/partida/TrashTVSaves/Options"
P="$D/partida/TrashTVSaves/$(sed -n 's/.*fileName_progress = "\(.*\)".*/\1/p' work/decomp/RobotGame/Global.cs)"
# Con armas: partida empezada, para entrar por "Continue"
[ -n "$ARMAS" ] && { for a in canPistol canDual canShotgun canMachineGun canBow canSticky canC4 canTVRemote canShoot; do printf "$a True\r\n"; done; printf 'start\r\n'; for a in Pistol Shotgun Bow C4 Sticky DualSub TV; do printf "hasCompleted${a}Loop False\r\n"; done; } > "$P"
timeout "${TOPE:-90}" build/pc/trashtv_pc.exe "${TRASHTV:-C:/Program Files (x86)/Steam/steamapps/common/Trash TV}" "$(cygpath -m "$D/partida")" --cuadros "$N" --foto "$F" "$(cygpath -m "$D/fotos")" --azar 7 ${G:+--guion "$G"} "$@"
echo "codigo $?"
