# Roadmap: Trash TV → PS Vita

✅ visto en la Vita · 🖥️ solo en PC o Vita3K · ⬜ pendiente. Objetivo: 60 fps fijos a 500/222 MHz.

**Estado (28-12-2026): el juego traducido arranca y se juega en Vita3K con sonido, táctil y guardado. En una Vita real arranca y se juega; falta medir a 500/222.**

## 0. Estudio
- 🖥️ Copia comprobada y huellas anotadas · 🖥️ Motor, gráficos y sonido medidos · 🖥️ Informe ([VIABILIDAD.md](VIABILIDAD.md))
- 🖥️ Visto bueno de la ruta, los controles y la imagen 4:3

## 1. Base
- 🖥️ Vita3K propio en `work/vita3k/`
- 🖥️ Lector de imágenes, letras, niveles y sonido
- 🖥️ Traducción de la lógica y sustituto de XNA
- 🖥️ Versión de PC para pruebas · ⬜ comparada con el original
- 🖥️ Convertidor de datos (1,2 GB → 265 MB)

## 2. Primera partida (Vita3K)
- 🖥️ Menú y niveles 9, 10 y 22 · primer nivel completo
- 🖥️ Mover, saltar, disparar, R (rueda) y L (arma anterior) · 🖥️ coger objetos y táctil
- 🖥️ Los 13 efectos traducidos; vistos solo algunos · ⬜ ver el resto · ⬜ pantalla partida
- 🖥️ Sonido y música
- 🖥️ Guardado, opciones y segundo arranque
- 🟨 **Prueba temprana en consola** de velocidad y memoria: hecha a 333/111 y 444/222; a 500 falta

## 3. Juego completo (Vita3K)
- 🖥️ Los 73 niveles abiertos uno a uno en PC · 🖥️ los 67 jugables encadenados en una sesión · ⬜ completados (solo el primero)
- ⬜ Todas las armas, enemigos, jefe y final
- 🖥️ Animaciones de tutorial
- ⬜ Partida completa de principio a fin

## 4. Consola
- 🟨 60 fps en todos los niveles: medidos los 67 en la .74 (15 s cada uno); 14 aún entre 57,5 y 59,5 (lista en CHECKPOINT)
- ⬜ RAM, VRAM, audio y carga de cada núcleo dentro de los límites
- ⬜ Sesión larga sin fugas · ⬜ Partida completa del usuario

## 5. Acabado
- 🖥️ Pantalla de carga (vista en la .74 por captura) · 🖥️ Menú MODS con fuentes (visto en la .74 por capturas) · 🖥️ LiveArea (instalado en la .74, sin ver)
- 🖥️ Convertidor, dos VPK y zip personal
- 🖥️ Herramienta de VPK personal y README al día (reglas 35 y 36 de VitaComun). El VPK lleva lógica traducida: **no se publica**; la release lleva solo la herramienta

## Decisiones pendientes
- Cooperativo: si se incluye y cómo. Ojo: con mando, el original no asigna botón a «suicidarse» (solo se usa con dos jugadores).

## Cambios respecto al original
- L cambia al arma anterior: con mando, el original no le daba botón.
- Arma directa tocando los márgenes de la pantalla.
- Sin opciones de pantalla ni de teclado; resolución fija. Los avisos nombran los botones de la Vita.
- Panel trasero y giro, sin uso: no hay puntería que afinar y un toque sin querer cambiaría de arma.
- Imágenes comprimidas y dibujadas a la altura de la Vita (544).
