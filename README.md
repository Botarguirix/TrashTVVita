# Trash TV → PS Vita

Port no oficial hecho a partir de la copia de Steam de cada persona. Aquí **no hay archivos del juego**: solo el programa propio y la herramienta que crea tu versión en tu PC (con una parte cifrada que solo abre quien tiene el juego, ver abajo). Trash TV es de sus autores.

El VPK lleva lógica traducida del juego, así que **no se publica ni se comparte**: cada persona saca el suyo.

## Versión admitida
Steam 1.0.0.0, build 534602. La herramienta lo comprueba por huella SHA-256 (`TrashTV.exe` = `90c24c66f38ab97bbcfe89e0e5f9b980dca93588aaf7e52622391be55487ddc0`).

## Cómo sacar tu VPK
En el PC (Windows) hacen falta: PowerShell 7, Git para Windows, Python 3, CMake, Ninja, MSYS2 con g++ (`ucrt64`) y VitaSDK con vitaGL. La herramienta no descarga nada; dice qué falta.

1. Arrastra la carpeta del juego sobre `CONVERTIR.bat` (o ábrelo si está en la ruta habitual de Steam).
2. En `salida/` (tarda unos minutos) quedan `trashtv.vpk`, `datos.pak`, `LEEME.txt` y un zip personal.
3. Copia `datos.pak` a `ux0:data/trashtv/` e instala el VPK.

**Mejoras de velocidad:** las del humo y los efectos de pantalla repiten cuentas del juego, así que van cifradas en `atajos.candado`. La llave sale de los archivos de tu copia: la herramienta las abre sola y sin el juego no se pueden leer.

## En la Vita
Visto en una consola real a 444/222 (el juego lo pide solo y gasta más batería; 500 solo con plugin). Hace falta HENkaku/Ensō y `libshacccg.suprx`.
- Los 67 niveles, unos 15 segundos cada uno desde la entrada: la mayoría a 60 fps una vez dentro; unos 13 entre 57,5 y 59,5.
- Sonido por debajo de 1 ms por cuadro.
- Al entrar desde el menú, la primera vez hay una parada de casi 2 segundos. Desde el siguiente arranque los dibujos se traen con la barra de carga (arrancar tarda 1 segundo más).
- El VPK que saca la herramienta usa la vitaGL de tu VitaSDK, así que al arrancar sale su logo, y lleva una burbuja y una portada sencillas, sin arte del juego.

**Sin probar:** completar el juego y una sesión larga.

## Controles
Los del mando original con sus nombres en la Vita; L cambia al arma anterior, R abre la rueda y los márgenes táctiles eligen arma.

## MODS
En **Options → MODS - Font** se cambia la letra: la original, cuatro de la propia Vita, 15 incluidas (licencia OFL, en `third_party/fuentes`) y las `.ttf` que dejes en `ux0:data/trashtv/fuentes/`.

## Desarrollo
`tools/compila.sh pc|vita|todo|personal` · paquete público: `pwsh tools/haz_publico.ps1` (solo lo que está en git).
`tools/traductor` pasa la lógica de C# a C++; `src/cs` sustituye a XNA; `src/rt`, `src/grafica`, `src/datos`, `src/audio`, `src/vita`, `src/pc` son el programa; `src/convierte` crea `datos.pak`.
Estado en `docs/CHECKPOINT.md` y plan en `docs/ROADMAP.md`.

## Licencia
El código propio de este repositorio es MIT (ver `LICENSE`). No cubre Trash TV, que es de sus autores, ni lo que la herramienta crea a partir del juego. `third_party/` conserva sus licencias.
