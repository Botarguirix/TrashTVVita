// Menu MODS: elegir la letra. La original, las que acompanan al programa y las .ttf que el usuario deje en <datos>/fuentes.
#include <algorithm>

#include "grafica/fuentes.h"
#include "grafica/pinta.h"
#include "rt/plataforma.h"

static std::vector<std::pair<std::string, std::string>> lista;  // nombre visible y archivo
static size_t cual;
static const char *kSistema[4] = {"Vita Bold", "Vita Regular", "Vita Narrow", "Vita Serif"};
static std::string ajustes() { return rutaGuardar + "/mods.ini"; }
static void aplica() {
    const int32_t t = plataformaMicros(); const std::string &r = lista[cual].second;
    if (r.size() == 1) pintaFuente(plataformaLetraSistema(r[0] - '0'));   // las del sistema van como "0".."3"
    else {
        std::vector<uint8_t> b;
        if (cual && (!leeArchivo(r, b) || b.size() > 2 * 1024 * 1024)) { anota("AVISO: no se puede usar la letra %s", r.c_str()); b.clear(); }
        pintaFuente(b);
    }
    anota("letra: %s, %.0f ms", lista[cual].first.c_str(), (plataformaMicros() - t) / 1000.0);
}
static void mete(const std::string &carpeta, const std::string &n) {
    std::string v = n.substr(0, n.size() - 4); std::replace(v.begin(), v.end(), '_', ' '); lista.push_back({v, carpeta + "/" + n});
}
void fuentesInicia(const std::string &propias) {
    lista = {{"Original", ""}};
    for (int i = 0; i < 4; i++) if (plataformaLetraSistema(i)) lista.push_back({kSistema[i], std::string(1, (char)('0' + i))});
    for (const char *n : {"Audiowide", "Bitcount_Double", "Handjet", "Jersey_10", "Jersey_15", "Micro_5", "Orbitron", "Pixelify_Sans", "Press_Start_2P", "Quantico", "Share_Tech_Mono", "Silkscreen", "Tiny5", "VT323", "Workbench"}) mete(propias, std::string(n) + ".ttf");
    std::vector<std::string> suyas; plataformaLista(rutaDatos + "/fuentes", suyas); std::sort(suyas.begin(), suyas.end());
    for (auto &n : suyas) if (n.size() > 4 && (n.compare(n.size() - 4, 4, ".ttf") == 0 || n.compare(n.size() - 4, 4, ".TTF") == 0)) mete(rutaDatos + "/fuentes", n);
    std::vector<uint8_t> b; if (!leeArchivo(ajustes(), b)) return;
    std::string g(b.begin(), b.end()); g = g.substr(0, g.find_first_of("\r\n"));
    for (size_t i = 1; i < lista.size(); i++) if (lista[i].first == g) { cual = i; aplica(); }
}
std::string mods_fuente() { return lista.empty() ? "Original" : lista[cual].first; }
void mods_fuente_siguiente() {
    if (lista.empty()) return;
    cual = (cual + 1) % lista.size(); aplica();
    if (FILE *f = fopen(ajustes().c_str(), "wb")) { fputs(lista[cual].first.c_str(), f); fclose(f); }
}
