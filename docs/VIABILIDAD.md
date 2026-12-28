# Trash TV: viabilidad (28-12-2026)

Todavía no hay port: lo marcado «estimado» está sin medir en la consola.

## Copia
Steam, App ID 343840, build 534602, manifiesto 2572017812834077877, 2.568 archivos, 1.243.382.561 bytes. Sin rastros de cracks ni emuladores de Steam.

| Archivo | SHA-256 |
|---|---|
| TrashTV.exe (1.0.0.0) | `90c24c66f38ab97bbcfe89e0e5f9b980dca93588aaf7e52622391be55487ddc0` |
| Content/Audio/Wave Bank.xwb | `23acab17ce77dcd9bf34327e39c04693e08406ac8e95334a8c22cd4d7f81e06e` |
| Content/Audio/Sound Bank.xsb | `6df2e6e37a7f23c450bf077869454017b8fde8abe73988a7c12bcfb6f1469190` |
| Content/Audio/LawriesXACT.xgs | `83832e506824af3c2fc26efc599b8bf26776b1c5d8edf861807549e408ab14fe` |
| Conjunta (líneas `sha256  ruta`, `os.walk` ordenado) | `f1d289b065e60fb191a6b406116397489bf078feab6c6f2f71d7315b65478fd8` |

## Medido en los archivos
- C# con XNA 4.0 (Direct3D 9) y .NET 4, 32 bits. Unas 24.000 líneas útiles en 331 archivos.
- Lógica a paso fijo (el de XNA por defecto, 60 por segundo).
- 70 niveles `.lvl`; el Hub mide 128×96 casillas de 32 px.
- 2.432 imágenes sin comprimir: 808 MiB. De ellas, 496 MiB son 8 animaciones de tutorial guardadas imagen a imagen.
- Texturas que la partida carga de golpe: 298, 66 MiB (16,5 MiB en DXT5).
- Superficies de trabajo: 36, 156,5 MiB; crecen en niveles altos. No caben en la Vita tal cual.
- 13 sombreadores de píxel 2.0, de 7 a 71 instrucciones.
- Imagen interna de 1024×768 (4:3). Por imagen: escena, luces, mezcla de luz, distorsión y pantalla final; una escena más en los niveles de «cambio de mundo».
- Sonido: 221 pistas, 369 MiB, 39 minutos, casi todo sin comprimir. 206 efectos de menos de 15 s ocupan 87,5 MiB.

## Presupuesto a 500/222 MHz (estimado)
| Recurso | Estimado | Límite |
|---|---|---|
| Lógica y preparar dibujo | 5–9 ms | 16,6 ms |
| GPU | 8–13 ms | 16,6 ms |
| RAM | 150–220 MiB | 381 MiB |
| VRAM | 60–85 MiB | 112 MiB |
| Audio | 0,3–0,7 ms | 1 ms |

## Ruta propuesta
Lógica original traducida automáticamente de C# a C++ (partiendo de una copia del traductor de ShogunShowdownVita) + sustituto propio de XNA + vitaGL.
- **vitaGL:** los 13 sombreadores son sencillos y es lo ya probado en los otros ports. vkvita es para juegos Vulkan y es GPL-3.0. sceGxm directo solo si las medidas demuestran que hace falta.
- **Alternativa:** reescribir el juego a mano. Se podría publicar el VPK, pero son meses y hay más riesgo de que no se sienta igual.

## Decisiones de diseño
- Dibujar a 725×544 en vez de 1024×768: la mitad de píxeles y sin reescalado final.
- Reutilizar superficies: de 36 a menos de 12.
- Escenario ya horneado al cargar el nivel, sin leer píxeles de la GPU durante la partida.
- Animaciones de tutorial: comprimidas y leídas por delante desde la tarjeta. El original lee sus píxeles en cada imagen: usar una copia en memoria normal.
- Efectos en ADPCM en memoria y música leída de la tarjeta.

## Qué irá justo
1. GPU en niveles de cambio de mundo, jefe y muerte (efectos a pantalla completa).
2. Memoria gráfica en niveles altos, que piden superficies de 2048×2048.
3. Letra pequeña: el juego se ve al 71 % de su tamaño interno.

## Publicación
El VPK con lógica traducida no se publica. Se publican el motor propio y el convertidor, con el que cada persona genera su VPK desde su copia.
