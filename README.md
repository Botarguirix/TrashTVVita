# Trash TV → PS Vita

Port no oficial hecho a partir de la copia de Steam de cada persona. Aquí **no hay archivos del juego**: solo el programa propio y la herramienta que crea tu versión en tu PC (con una parte cifrada que solo abre quien tiene el juego, ver abajo). Trash TV es de sus autores.

El VPK lleva lógica traducida del juego, así que **no se publica ni se comparte**: cada persona saca el suyo.

## Versión admitida
Steam 1.0.0.0, build 534602. La herramienta lo comprueba por huella SHA-256 (`TrashTV.exe` = `90c24c66f38ab97bbcfe89e0e5f9b980dca93588aaf7e52622391be55487ddc0`).

## Cómo sacar tu VPK
En el PC (Windows) hacen falta: PowerShell 7, Git para Windows, Python 3, CMake, Ninja, MSYS2 con g++ (`ucrt64`) y VitaSDK con vitaGL. La herramienta no descarga nada; dice qué falta.

1. Arrastra la carpeta del juego sobre `CONVERTIR.bat` (o ábrelo si está en la ruta habitual de Steam).
2. En `salida/` quedan `trashtv.vpk`, `datos.pak`, `LEEME.txt` y un zip personal.
3. Copia `datos.pak` a `ux0:data/trashtv/` e instala el VPK.

**Mejoras de velocidad:** las del humo y los efectos de pantalla repiten cuentas del juego, así que van cifradas en `atajos.candado`. La llave sale de los archivos de tu copia: la herramienta las abre sola y sin el juego no se pueden leer.

## En la Vita
Visto en una consola real a 444/222 (el juego lo pide solo; 500 solo con plugin): menú y niveles 9, 22 y 46 a 60 fps; nivel 13 a 57,5–60. Sonido por debajo de 1 ms. Al entrar en un nivel hay una parada de 1 a 2 s.
**Sin probar:** completar el juego, dos jugadores (no hay pantalla partida) y una sesión larga.

## Controles
Los del mando original con sus nombres en la Vita; L cambia al arma anterior, R abre la rueda y los márgenes táctiles eligen arma.

## MODS
En **Options → MODS - Font** se cambia la letra: la original, cuatro de la propia Vita, 15 incluidas (licencia OFL, en `third_party/fuentes`) y las `.ttf` que dejes en `ux0:data/trashtv/fuentes/`.

## Desarrollo
`tools/compila.sh pc|vita|todo|personal` · paquete público: `pwsh tools/haz_publico.ps1` (solo lo que está en git).
`tools/traductor` pasa la lógica de C# a C++; `src/cs` sustituye a XNA; `src/rt`, `src/grafica`, `src/datos`, `src/audio`, `src/vita`, `src/pc` son el programa; `src/convierte` crea `datos.pak`.
Estado en `docs/CHECKPOINT.md` y plan en `docs/ROADMAP.md`.
