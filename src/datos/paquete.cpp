#include "datos/paquete.h"

#include <algorithm>
#include <cstring>

#include "rt/plataforma.h"

struct Entrada { std::string nombre; uint64_t pos; uint32_t n; };
static std::vector<Entrada> todas;
static Trozos *archivo;
static std::string ruta;
static std::string limpio(const std::string &r) {
    std::string s; for (char c : r) { c = c == '\\' ? '/' : (char)tolower((unsigned char)c); if (c == '/' && (s.empty() || s.back() == '/')) continue; s += c; }
    if (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}
bool paqueteAbre(const std::string &r) {
    uint32_t c[8]; ruta = r; archivo = abreTrozos(r); if (!archivo) return false;
    if (!leeTrozo(archivo, 0, c, 32) || c[0] != kMagiaPaquete || c[1] != kVersionPaquete) { anota("ERROR: datos.pak es de otra version o esta roto"); cierraTrozos(archivo); archivo = nullptr; return false; }
    std::vector<uint8_t> b(c[4]); if (!leeTrozo(archivo, (uint64_t)c[3] << 4, b.data(), b.size())) { anota("ERROR: datos.pak esta incompleto"); cierraTrozos(archivo); archivo = nullptr; return false; }
    todas.reserve(c[2]);
    for (size_t p = 0; p + 12 <= b.size();) { uint32_t e[3]; memcpy(e, &b[p], 12); p += 12; if (p + e[2] > b.size()) break; todas.push_back({std::string((char *)&b[p], e[2]), (uint64_t)e[0] << 4, e[1]}); p += e[2]; }
    std::sort(todas.begin(), todas.end(), [](const Entrada &x, const Entrada &y) { return x.nombre < y.nombre; });
    return todas.size() == c[2];
}
bool paqueteHay() { return archivo; }
static size_t desde(const std::string &s) { return std::lower_bound(todas.begin(), todas.end(), s, [](const Entrada &e, const std::string &x) { return e.nombre < x; }) - todas.begin(); }
bool paqueteLee(const std::string &nombre, std::vector<uint8_t> &b) {
    const std::string s = limpio(nombre); const size_t i = desde(s); if (i >= todas.size() || todas[i].nombre != s) return false;
    b.resize(todas[i].n); return leeTrozo(archivo, todas[i].pos, b.data(), b.size());
}
bool paqueteExiste(const std::string &nombre) {
    const std::string s = limpio(nombre); size_t i = desde(s); if (i < todas.size() && todas[i].nombre == s) return true;
    i = desde(s + "/"); return i < todas.size() && todas[i].nombre.compare(0, s.size() + 1, s + "/") == 0;
}
bool paqueteLista(const std::string &carpeta, std::vector<std::string> &v) {
    const std::string s = limpio(carpeta) + "/";
    for (size_t i = desde(s); i < todas.size() && todas[i].nombre.compare(0, s.size(), s) == 0; i++) if (todas[i].nombre.find('/', s.size()) == std::string::npos) v.push_back(todas[i].nombre.substr(s.size()));
    return true;
}
Trozos *paqueteSitio(const std::string &nombre, uint64_t &pos, uint32_t &n) {
    const std::string s = limpio(nombre); const size_t i = desde(s); if (!archivo || i >= todas.size() || todas[i].nombre != s) return nullptr;
    pos = todas[i].pos; n = todas[i].n; return abreTrozos(ruta);
}
