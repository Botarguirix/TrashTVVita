#include "datos/paquete.h"

#include <algorithm>
#include <atomic>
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
// Los videos de las teles son cientos de fotogramas sueltos que el juego pide en orden, dos por cuadro: un hilo trae los siguientes de una vez.
static struct Adelanto { uint64_t de = 0, a = 0; uint32_t uso = 0; std::vector<uint8_t> b; } adel[3];
static std::atomic<int> encargo{-1}; static bool conHilo; static uint32_t usosAdel;  // el trozo encargado es del hilo hasta que vuelve a -1; los demas, del juego
static void hiloAdelanto() {
    Trozos *t = abreTrozos(ruta);
    for (;;) {
        const int k = encargo.load(std::memory_order_acquire); if (k < 0) { plataformaDuerme(2000); continue; }
        Adelanto &x = adel[k]; x.b.resize((size_t)(x.a - x.de)); if (!t || !leeTrozo(t, x.de, x.b.data(), x.b.size())) x.de = x.a = 0;
        encargo.store(-1, std::memory_order_release);
    }
}
static bool adelantado(const Entrada &e, std::vector<uint8_t> &b) {
    for (int k = 0; k < 3; k++) {
        Adelanto &x = adel[k]; const bool suyo = encargo.load(std::memory_order_acquire) == k; if (e.pos < x.de || e.pos + e.n > x.a) continue;
        if (suyo) { while (encargo.load(std::memory_order_acquire) == k) plataformaDuerme(300); if (e.pos < x.de || e.pos + e.n > x.a) return false; }
        x.uso = ++usosAdel; b.assign(x.b.begin() + (size_t)(e.pos - x.de), x.b.begin() + (size_t)(e.pos - x.de) + e.n); return true;
    }
    return false;
}
static void adelanta(const std::string &s) {
    size_t f = s.rfind('.'), i = f; if (f == std::string::npos) return;
    while (i > 0 && isdigit((unsigned char)s[i - 1])) i--;
    if (i == f || f - i > 6) return;
    const int num = atoi(s.c_str() + i); const std::string pre = s.substr(0, i), fin = s.substr(f); if (encargo.load(std::memory_order_acquire) != -1) return;
    uint64_t de = 0, a = 0;
    for (int k = 1; k <= 24; k++) {
        char c[16]; snprintf(c, sizeof c, "%0*d", (int)(f - i), num + k); const std::string q = pre + c + fin; const size_t j = desde(q); if (j >= todas.size() || todas[j].nombre != q) break;
        const Entrada &e = todas[j]; const uint64_t z = e.pos + e.n; bool ya = false; for (auto &x : adel) ya |= e.pos >= x.de && z <= x.a;
        if (!a) { if (ya) continue; de = e.pos; a = z; continue; }
        if (std::max(a, z) - std::min(de, e.pos) > 1300 * 1024) break;
        de = std::min(de, e.pos); a = std::max(a, z);
    }
    if (!a) return;
    int v = 0; for (int k = 1; k < 3; k++) if (adel[k].uso < adel[v].uso) v = k;
    adel[v].de = de; adel[v].a = a; adel[v].uso = ++usosAdel; encargo.store(v, std::memory_order_release);
    if (!conHilo) { conHilo = true; if (!plataformaHilo(hiloAdelanto)) { adel[v].de = adel[v].a = 0; encargo = -2; } }  // sin hilo se lee como siempre
}
bool paqueteLee(const std::string &nombre, std::vector<uint8_t> &b) {
    const std::string s = limpio(nombre); const size_t i = desde(s); if (i >= todas.size() || todas[i].nombre != s) return false;
    if (s.compare(0, 15, "content/videos/") == 0) { const bool ya = adelantado(todas[i], b); adelanta(s); if (ya) return true; }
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
