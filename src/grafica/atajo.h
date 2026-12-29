// Versiones rapidas de los efectos del juego. Reescriben efectos suyos: viven en work/atajos (privado) y son opcionales.
#pragma once
#include <vector>
struct Vert { float x, y, u, v; uint32_t c; };
struct Atajo { const char *vert = nullptr, *frag = nullptr; unsigned cons = 0, muestras = 0; float c[4][4] = {}; unsigned bastos = 0; };  // bastos: unidades cuyo lienzo puede tener la mitad de puntos
// Da el programa que equivale a "nombre" con esos parametros (y puede trocear los cuadros). Falso: se usa el normal.
extern bool (*atajoEfecto)(const char *nombre, const float *const *p, std::vector<Vert> &v, Atajo &a);
