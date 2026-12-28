# Checkpoint (28-12-2026)

- **Hito 1 🖥️:** el juego traducido arranca en el Vita3K propio: menú, y niveles 9, 10 y 22 (andar, saltar, disparar). Se ve como en la versión de PC. **Nada visto aún en una Vita.**
- **Cómo se hace:** `bash tools/compila.sh pc|vita|todo` → `build/pc/convierte.exe "<carpeta del juego>" build/datos.pak` → `pwsh tools/vita3k.ps1 -Prueba <archivo>`. En PC: `tools/prueba_pc.sh`.
- **Pruebas en la consola virtual** (`prueba.txt`, solo VPK de pruebas): `nivel N`, `fotos a b c`, `volcar N` (cada capa del cuadro), `banco`, o `cuadro botones(hex) duración`.
- **Datos:** 1,2 GB → 164 MB (`datos.pak`); imágenes en memoria de ~210 a 37–72 MiB, casi iguales a la vista.
- **Sin hacer:** sonido (mudo), vídeos (en negro), pantalla partida, avisos con los botones de la Vita, dibujos de las armas en los márgenes táctiles, pantalla de carga.
- **Armas 🖥️:** R + dirección abre la rueda y elige; L vuelve al arma anterior. **Sin comprobar:** el táctil (ocho botones en los márgenes) compila, pero no se ha visto actuar.
- **Riesgos para 60 fps:** entrar a un nivel deja un cuadro de 0,3 a 21 s (el juego dibuja y lee todo de golpe) y en los niveles 10 y 22 la lógica marcó 17–75 ms de media en Vita3K mientras cargaba. Vita3K no vale para medir: hace falta la prueba temprana en consola.
- **Bordes de colores del nivel 22:** no es un fallo; el original insinúa así «el otro mundo» si se lleva el mando de la tele.
- **Lección para todos (falta pasarla a `_VitaComun`, que no se puede tocar sin permiso):** en Vita3K, si lo primero que se pinta con vitaGL es la pantalla, los lienzos ya no reciben nada y se pierde lo siguiente. Arreglo: antes de nada, limpiar un lienzo de 16x16 y después las tres limpiezas de pantalla. Probado con `banco`; en consola, sin comprobar.
- **Privado:** `work/` y `build/` (código leído o traducido, datos y VPK). Los VPK de ahora llevan lógica traducida: no se publican.
- **Siguiente:** prueba temprana en consola (pedir una Vita) o sonido.
- **Aviso:** quedaban 13 GB libres en C:.
