// Lo que cada plataforma (PC o Vita) da al juego.
#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

void anota(const char *f, ...);
int32_t plataformaMilis();
int32_t plataformaMicros();  // solo para medir
void plataformaDuerme(int micros);
struct Dibujante; Dibujante *plataformaLetraSistema(int cual);  // 0 negrita, 1 normal, 2 estrecha, 3 con remates; null: no hay
void plataformaLista(const std::string &carpeta, std::vector<std::string> &nombres);
bool plataformaHilo(void (*f)());  // tareas de fondo, con menos prisa que el juego
int plataformaEmpieza();      // pasos de logica de este cuadro; negativo: salir
void plataformaMitad();       // entre la logica y el dibujo
void plataformaAcaba();       // el cuadro esta dibujado: mostrarlo

struct Mando { int botones = -1; float ejes[6] = {}; float vibra[2] = {}; };  // botones con los bits de XNA; -1: no conectado
extern Mando mandos[4];
extern uint32_t teclas[8];
extern int raton[4];
extern std::string rutaDatos, rutaGuardar;   // carpeta con Content y carpeta de partidas

struct Trozos;                // un archivo grande abierto, del que se leen partes
Trozos *abreTrozos(const std::string &r);
void cierraTrozos(Trozos *t);
bool leeTrozo(Trozos *t, uint64_t pos, void *d, size_t n);
bool leeDatos(const std::string &r, std::vector<uint8_t> &b);   // del juego: datos.pak si lo hay; si no, archivo suelto
bool leeArchivo(const std::string &r, std::vector<uint8_t> &b);
