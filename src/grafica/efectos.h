// Un efecto de pantalla del juego: lo genera tools/efectos.py en build/ a partir de la copia del usuario.
#pragma once
struct ParamDef { const char *nombre; int n, elementos; const float *inicial; };
struct EfectoDef { const char *nombre, *texto; const ParamDef *pars; int npars; void (*calcula)(const float *const *p, double (*c)[4]); unsigned cons, muestras; };
extern const EfectoDef efectosJuego[];
