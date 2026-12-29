#!/bin/bash
# Traduce la logica de la copia del usuario y compila. Uso: tools/compila.sh pc|vita|todo|personal (convertidor de datos y VPK)
set -e
cd "$(dirname "$0")/.."
export VITASDK="${VITASDK:-C:/vitasdk}"; export PATH="$PATH:/c/msys64/ucrt64/bin:$(cygpath -u "$VITASDK")/bin"
JUEGO="${TRASHTV:-C:/Program Files (x86)/Steam/steamapps/common/Trash TV}"
PY="${PYTHON:-python}"
if { [ ! -f work/atajos/humo.cpp ] || [ ! -f work/atajos/efectos_rapidos.cpp ]; } && [ -f atajos.candado ]; then $PY tools/candado.py abre "$JUEGO"; fi
if [ -f work/atajos/humo.cpp ]; then A=work/atajos/humo.cpp; else A=; echo "aviso: sin atajos privados (work/atajos); el humo ira mas lento"; fi
GEN=build/gen OBJ=build/pc/obj
mkdir -p $GEN $OBJ
if [ ! -f build/cs/mscorlib.dll ] || [ -n "$(find src/cs tools/compila_cs.ps1 -newer build/cs/mscorlib.dll)" ]; then pwsh -NoProfile -File tools/compila_cs.ps1; fi
if [ ! -f $GEN/informe.txt ] || [ -n "$(find build/cs/mscorlib.dll tools/traductor/*.py src/rt/*.cpp $A src/rt/rt.h -newer $GEN/informe.txt)" ]; then $PY tools/traductor/traduce.py "$JUEGO/TrashTV.exe" build/cs/mscorlib.dll $GEN --rt src/rt --partes 24; fi
if [ ! -f $GEN/efectos.cpp ] || [ tools/efectos.py -nt $GEN/efectos.cpp ]; then $PY tools/efectos.py "$JUEGO/Content/shaders" $GEN/efectos.cpp; fi
convertidor() {
  CV="src/convierte/convierte.cpp src/convierte/sonido.cpp src/audio/banco.cpp"; mkdir -p build/pc
  [ -f build/pc/convierte.exe ] && [ -z "$(find $CV src/audio/*.h src/convierte/*.h src/datos/*.h -newer build/pc/convierte.exe)" ] || g++ -std=c++17 -O3 -municode -Isrc -Wall -Wextra $CV -static -o build/pc/convierte.exe
}
if [ "$1" = personal ]; then convertidor; elif [ "$1" != vita ]; then
  F="-std=c++17 -O2 -Isrc -I$GEN -fwrapv -fno-strict-aliasing -ffp-contract=off"
  for f in src/rt/*.cpp src/grafica/*.cpp src/datos/*.cpp src/audio/*.cpp src/pc/*.cpp work/atajos/*.cpp $GEN/*.cpp; do [ -f "$f" ] || continue
    o=$OBJ/$(basename "$f" .cpp).o; W="-Wall -Wextra -Wno-invalid-offsetof"; [[ $f == build/* ]] && W="-w -O1"
    if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ $GEN/tipos.h -nt "$o" ] || [ -n "$(find src -name '*.h' -newer "$o")" ]; then echo "g++ $F $W -c '$f' -o '$o'"; fi
  done | xargs -d '\n' -P 10 -I{} bash -c '{}'
  for o in $OBJ/codigo_*.o; do [ -f $GEN/$(basename $o .o).cpp ] || rm -f "$o"; done
  g++ $OBJ/*.o -static -o build/pc/trashtv_pc.exe -lSDL2 -lopengl32 -lz -lsetupapi -limm32 -lversion -lwinmm -lgdi32 -lole32 -loleaut32 -luuid -lcfgmgr32 -lhid
  convertidor
  echo "PC listo"
fi
if [ "$1" != pc ]; then
  cmake -S . -B build/vita -G Ninja >/dev/null && cmake --build build/vita
fi
