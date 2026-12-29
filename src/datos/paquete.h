// datos.pak: todos los archivos del juego, ya convertidos, en uno solo. Lo crea src/convierte y lo lee el juego.
// Cabecera de 32 octetos: magia, version, archivos, sitio del indice / 16, octetos del indice. Indice: sitio / 16, tamano, largo del nombre, nombre en minusculas.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

enum : uint32_t { kMagiaPaquete = 0x4b505454, kVersionPaquete = 1, kMagiaImagen = 0x31565454 };
enum { I_RGBA, I_PALETA, I_DXT1, I_DXT5 };
// Imagen: magia, ancho y alto del juego, ancho y alto guardados, los mismos con relleno, tipo, octetos; y los datos.
struct CabImagen { uint32_t magia, w, h, a, b, pw, ph, tipo, n; };

bool paqueteAbre(const std::string &r);
bool paqueteHay();
// Trae de antemano esos archivos (hasta "tope" octetos); cada uno se entrega una vez desde la memoria.
void paqueteAdelanta(const std::vector<std::string> &nombres, size_t tope, uint32_t &previsto, void (*avanza)(uint32_t octetos));
std::vector<std::string> paqueteApuntados();                           // dibujos y niveles pedidos desde la llamada anterior
extern void (*paqueteAlLeer)(uint32_t octetos);                       // para la barra de carga
bool paqueteLee(const std::string &nombre, std::vector<uint8_t> &b);    // el nombre, con cualquier mezcla de barras y mayusculas
bool paqueteExiste(const std::string &nombre);                          // archivo o carpeta
bool paqueteLista(const std::string &carpeta, std::vector<std::string> &v);
struct Trozos;
Trozos *paqueteSitio(const std::string &nombre, uint64_t &pos, uint32_t &n);   // donde esta dentro de datos.pak, para leerlo por partes desde otro hilo
