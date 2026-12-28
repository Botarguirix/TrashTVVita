// Banco de sonidos del original (formato XACT 3): que ondas suenan con cada nombre, a que volumen y tono, y como cambian con la distancia.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

enum { V_ANGULO = 3, V_DOPPLER = 4, V_SOLTAR = 2, V_DISTANCIA = 6, kVariables = 16 };
struct Curva { int variable, que; std::vector<std::pair<float, float>> p; };  // que: 0 volumen (centesimas de dB), 1 tono (centesimas de semitono)
struct Variable { std::string nombre; float ini, min, max; };
struct PistaS { uint32_t onda; float db; bool bucle, bajo; float corte; int tono[2]; float vol[2]; bool varTono, varVol; std::vector<int> curvas; };
struct Sonido { int categoria; float db; int tono; bool eco; std::vector<int> curvas; std::vector<PistaS> pistas; };
struct Opcion { int sonido; float a, b; };
struct Aviso { int modo = 0, variable = -1, limite = 255, alLlenar = 0, entra = 0, sale = 0; bool rango = false; std::vector<Opcion> ops; };  // lo que el juego pide por su nombre
struct Banco {
    std::vector<Curva> curvas; std::vector<Variable> variables; std::vector<std::string> categorias; std::vector<float> dbCategoria;
    std::vector<Sonido> sonidos; std::vector<Aviso> avisos; std::map<std::string, int> nombres;
};
bool bancoLee(Banco &b, const std::vector<uint8_t> &xsb, const std::vector<uint8_t> &xgs);
float curvaEn(const Curva &c, float x);
