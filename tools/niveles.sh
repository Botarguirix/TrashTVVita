#!/bin/bash
# Recorre niveles en PC, varios a la vez: entra, se mueve, salta, dispara con cada arma y anota caidas, errores y tiempos.
# Uso: niveles.sh <carpeta de salida> <cuadros> <niveles...>
D=$1 N=$2; shift 2; mkdir -p "$D"
G="$D/guion.txt"; { echo "250 A 5"; for i in 0 1 2 3 4 5 6 7; do c=$((420+i*60)); echo "$c T$i 1"; echo "$((c+5)) B 30"; echo "$c $([ $((i%4)) -lt 2 ] && echo DE || echo IZ) 50"; echo "$((c+20)) A 15"; echo "$((c+40)) X 5"; done; } > "$G"
printf '%s\n' "$@" | ARMAS=1 TOPE=${TOPE:-45} xargs -P ${PAR:-4} -I{} bash -c 'bash tools/prueba_pc.sh "'"$D"'/n{}" '"$N"' 400,'"$((N-20))"' "'"$G"'" --nivel {} --pak build/datos.pak > "'"$D"'/n{}.log" 2>&1'
for n in "$@"; do l="$D/n$n.log"; echo "nivel $n: $(grep -c excepcion "$l") excepciones, $(grep -oE 'CAIDA.*|codigo .*' "$l" | tr '\n' ' ') $(grep ^cuadro "$l" | tail -1 | sed -E 's/\|.*imagenes/imagenes/;s/, [0-9]+ limpiezas//')"; done
