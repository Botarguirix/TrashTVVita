#include "datos/paquete.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>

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
// Los videos de las teles son cientos de fotogramas sueltos que el juego pide en orden, uno o dos por cuadro: un hilo trae los
// siguientes por delante, en lecturas cortas. El juego solo espera (como mucho una lectura) si le alcanza. Dentro de datos.pak no
// estan seguidos: se juntan los vecinos en una lectura solo cuando apenas sobra nada entre ellos.
constexpr size_t kDel = 48;
static std::vector<uint8_t> cola[kDel]; static std::mutex cierraCola; static size_t primero, ultimo; static bool conHilo, sinHilo;
static std::atomic<uint32_t> pedido{0}, hecho{0}; static std::atomic<size_t> cab{0}, listo{0}; static std::atomic<bool> roto{false};
static void hiloAdelanto() {
    Trozos *t = abreTrozos(ruta); uint32_t g = 0; size_t i = 0, fin = 0; std::vector<uint8_t> b;
    for (;;) {
        if (pedido.load() != g) { std::lock_guard<std::mutex> c(cierraCola); g = pedido.load(); i = primero; fin = ultimo; listo = i; hecho = g; }
        const size_t tope = std::min(fin, cab.load() + kDel); if (i >= tope) { plataformaDuerme(2000); continue; }
        uint64_t a = todas[i].pos, z = a + todas[i].n, util = todas[i].n; size_t m = i + 1;
        for (; m < tope && m < i + 6; m++) { const Entrada &e = todas[m]; const uint64_t x = std::min(a, e.pos), y = std::max(z, e.pos + e.n); if (y - x > (util + e.n) * 5 / 4) break; a = x; z = y; util += e.n; }
        b.resize((size_t)(z - a)); if (!t || !leeTrozo(t, a, b.data(), b.size())) { roto = true; fin = i; continue; }
        for (; i < m; i++) { const uint8_t *d = b.data() + (size_t)(todas[i].pos - a); cola[i % kDel].assign(d, d + todas[i].n); }
        listo = i;
    }
}
static bool adelantado(size_t i, std::vector<uint8_t> &b) {
    if (!conHilo || roto || i < cab.load() || i >= cab.load() + kDel || i >= ultimo) return false;
    cab = i;  // lo anterior ya se puede pisar
    while (hecho.load() != pedido.load() || listo.load() <= i) { if (roto) return false; plataformaDuerme(300); }
    b.swap(cola[i % kDel]); cab = i + 1; return b.size() == todas[i].n;
}
// El juego ha pedido algo que no estaba: se empieza a traer lo que viene detras en la misma carpeta.
static void adelanta(size_t i) {
    const size_t corte = todas[i].nombre.rfind('/') + 1; size_t j = i + 1;
    while (j < todas.size() && !todas[j].nombre.compare(0, corte, todas[i].nombre, 0, corte)) j++;
    if (sinHilo || j == i + 1) return;
    { std::lock_guard<std::mutex> c(cierraCola); primero = i + 1; ultimo = j; cab = i + 1; pedido++; }
    if (!conHilo) { conHilo = plataformaHilo(hiloAdelanto); sinHilo = !conHilo; }  // sin hilo se lee como siempre
}
// Al entrar en la primera partida el juego pide cientos de dibujos sueltos y la tarjeta tardaba 1,6 s: se traen antes, juntando los
// vecinos, y cada uno se suelta al usarse. Cuales son lo apunta el propio juego (paqueteApuntados).
static std::vector<std::vector<uint8_t>> traidos; static std::vector<std::string> apuntados;
void paqueteAdelanta(const std::vector<std::string> &nombres, size_t tope, uint32_t &previsto, void (*avanza)(uint32_t)) {
    std::vector<size_t> v;
    for (const std::string &s : nombres) { const size_t i = desde(s); if (i < todas.size() && todas[i].nombre == s && todas[i].n <= tope) { v.push_back(i); tope -= todas[i].n; previsto += todas[i].n; } }
    std::sort(v.begin(), v.end(), [](size_t x, size_t y) { return todas[x].pos < todas[y].pos; }); v.erase(std::unique(v.begin(), v.end()), v.end());
    traidos.resize(todas.size()); std::vector<uint8_t> b;
    for (size_t k = 0; k < v.size();) {
        const uint64_t a = todas[v[k]].pos; uint64_t fin = a + todas[v[k]].n; size_t m = k + 1;
        for (; m < v.size(); m++) { const Entrada &e = todas[v[m]]; if (e.pos - fin > 32 * 1024 || e.pos + e.n - a > 1024 * 1024) break; fin = e.pos + e.n; }
        b.resize((size_t)(fin - a)); if (!leeTrozo(archivo, a, b.data(), b.size())) return;
        uint32_t util = 0;
        for (; k < m; k++) { const uint8_t *d = b.data() + (size_t)(todas[v[k]].pos - a); traidos[v[k]].assign(d, d + todas[v[k]].n); util += todas[v[k]].n; }
        if (avanza) avanza(util);
    }
}
std::vector<std::string> paqueteApuntados() { std::vector<std::string> v; v.swap(apuntados); return v; }
void (*paqueteAlLeer)(uint32_t) = nullptr;
bool paqueteLee(const std::string &nombre, std::vector<uint8_t> &b) {
    const std::string s = limpio(nombre); const size_t i = desde(s); if (i >= todas.size() || todas[i].nombre != s) return false;
    if (s.compare(0, 15, "content/videos/") == 0) { if (adelantado(i, b)) return true; adelanta(i); }
    if (s.compare(0, 15, "content/videos/") && s.compare(0, 14, "content/audio/")) {
        apuntados.push_back(s);
        if (i < traidos.size() && !traidos[i].empty()) { b.swap(traidos[i]); std::vector<uint8_t>().swap(traidos[i]); return true; }
    }
    b.resize(todas[i].n); if (paqueteAlLeer) paqueteAlLeer(todas[i].n); return leeTrozo(archivo, todas[i].pos, b.data(), b.size());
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
