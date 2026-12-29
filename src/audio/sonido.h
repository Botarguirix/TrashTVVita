// Sonido: los avisos del juego (hilo principal), la mezcla (hilo propio) y la lectura de la musica desde la tarjeta (otro hilo).
#pragma once
#include <cstdint>
#include <string>

constexpr int kSalida = 44100;
// --- hilo del juego
bool sonidoAbre();                       // lee bancos y fichas de datos.pak; sin ellos, todo sigue pero en silencio
void sonidoCuadro();                     // una vez por cuadro: volumenes, distancias y finales
void sonidoPublica();                    // tras la logica: empieza a sonar todo lo pedido en este cuadro
int categoriaDe(const std::string &n);
void categoria(int c, int que, float v); // 0 parar, 1 pausa, 2 seguir, 3 volumen, 4 parar ya
void variableGlobal(const std::string &n, float v);
int avisoNuevo(const std::string &n);    // 0: no existe
void avisoSuelta(int c);
int avisoEstado(int c);                  // 0 listo, 1 sonando, 2 parando, 3 parado
void avisoToca(int c);
void avisoPara(int c, bool ya);
void avisoVariable(int c, const std::string &n, float v);
void avisoSitio(int c, float ex, float ey, float ez, float ox, float oy, float oz);
extern bool sonidoCuenta;                // pruebas: anotar cada sonido que empieza
// --- hilos de la plataforma
bool sonidoCarga();                      // un paso: lee un trozo de los efectos cortos o de la musica; falso si no hay nada que hacer
void mezcla(int16_t *sale, int n);       // n muestras en estereo (hasta 1024)
struct EstadoSonido { int voces, mezcladas, flujos, tarde, octetos; bool listo; };
EstadoSonido sonidoEstado();
float sonidoPrueba(); extern uint32_t sonidoPartes[8];
