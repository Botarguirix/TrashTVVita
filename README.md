# Trash TV → PS Vita (privado)

Port personal de Trash TV a partir de la copia de Steam de cada uno. Aquí **no hay nada del juego**: solo las herramientas y el programa propio.

- `tools/traductor`: pasa la lógica del juego de C# a C++ (la salida queda en `build/`, que no se sube).
- `src/cs`: sustituto propio de XNA y de la parte de .NET que usa el juego.
- `src/rt`, `src/grafica`, `src/datos`, `src/audio`: base, dibujo, lectura de datos y sonido. `src/vita` y `src/pc`: cada plataforma.
- `src/convierte`: convertidor de los datos originales a `datos.pak`.

Versión admitida: Steam 1.0.0.0, build 534602 (huellas en [docs/VIABILIDAD.md](docs/VIABILIDAD.md)). El VPK lleva lógica traducida del juego, así que no se publica: cada persona saca el suyo. Nada probado aún en una Vita.

Estado en [docs/CHECKPOINT.md](docs/CHECKPOINT.md) y plan en [docs/ROADMAP.md](docs/ROADMAP.md).
