// sonidos.bin (dentro de datos.pak): las ondas del juego, comprimidas en grupos de 28 muestras que ocupan 16 octetos por canal.
// Cabecera: magia y numero de ondas; luego una ficha por onda, con el mismo numero que en el banco original. En estereo los grupos van alternados: izquierda, derecha.
#pragma once
#include <cstdint>
enum : uint32_t { kMagiaSonido = 0x53565454, kGrupo = 28, kOctGrupo = 16 };
struct FichaOnda { uint32_t pos, n, muestras, hz, canales; };  // pos: desde el principio de sonidos.bin; n = 0: el juego no la usa
constexpr int kFiltro[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
