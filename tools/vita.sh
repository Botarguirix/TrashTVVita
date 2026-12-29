#!/bin/bash
# Pasa una prueba en la consola reservada (se ejecuta DENTRO de WSL): sube la orden, lanza, captura, cierra y baja el registro.
# Uso: vita.sh <carpeta de salida> <etiqueta> <segundos> <archivo de prueba> [segundos de cada captura...]
# La consola se elige fuera: VITA_AGENT_SCRIPT=~/wsl-agent-<proyecto>.sh. Reservarla antes.
A="bash ${VITA_AGENT_SCRIPT:-$HOME/wsl-agent-trashtv.sh}"; O=$1 E=$2 T=$3 P=$4; shift 4; D=ux0:data/trashtv; ID=TRTV00002; S=$(date +%H%M%S); mkdir -p "$O"
mal(){ grep -qE '"status":"(ok|accepted)"|"complete":true' <<<"$1" || echo "$2: $(tail -c 250 <<<"$1")"; }
$A fs mkdir --yes $D/pruebas >/dev/null 2>&1
$A fs move --yes $D/prueba.txt $D/pruebas/orden-$S.txt >/dev/null 2>&1; $A fs move --yes $D/registro.txt $D/pruebas/registro-antes-$S.txt >/dev/null 2>&1
{ cat "$P"; echo; echo "fotos 9$S"; } > ~/tt_orden.txt   # siempre distinta: si es identica a otra ya subida, la herramienta la da por hecha y no la copia
mal "$($A fs upload --yes ~/tt_orden.txt $D/prueba.txt 2>&1)" "subir orden"
mal "$($A app launch $ID 2>&1)" lanzar; I=$(date +%s)
while :; do t=$(( $(date +%s) - I )); [ $t -ge $T ] && break
  if [ -n "$1" ] && [ $t -ge "$1" ]; then mal "$($A screen capture --output "$O/$E-$1.jpg" 2>&1)" "captura $1"; shift; else $A screen on >/dev/null 2>&1; sleep 3; fi; done
mal "$($A app close $ID 2>&1)" cerrar; sleep 2
mal "$($A fs move --yes $D/registro.txt $D/pruebas/registro-$E-$S.txt 2>&1)" "mover registro"
mal "$($A fs move --yes $D/prueba.txt $D/pruebas/orden-$E-$S.txt 2>&1)" "retirar orden"
mal "$($A fs download $D/pruebas/registro-$E-$S.txt "$O/$E.txt" 2>&1)" "bajar registro"
cut -c1-330 "$O/$E.txt" | tail -n "${LINEAS:-40}"
