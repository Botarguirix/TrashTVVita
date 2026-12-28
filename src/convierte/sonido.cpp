// Ondas de "Wave Bank.xwb" a sonidos.bin: 3,5 veces menos sitio, y sumarlas en la Vita cuesta muy poco.
#include <algorithm>
#include <atomic>
#include <climits>
#include <cstring>
#include <map>
#include <set>
#include <thread>
#include <vector>

#include "audio/formato.h"
#include "audio/banco.h"
#include "convierte/sonido.h"

using Oct = std::vector<uint8_t>;
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

static void comprime(const int16_t *s, uint32_t n, int paso, uint8_t *o) {  // un canal; paso: canales de s; o: cada grupo a kOctGrupo*paso
    int a1 = 0, a2 = 0;
    for (uint32_t g = 0; g < n; g += kGrupo, o += kOctGrupo * paso) {
        int x[kGrupo]; for (uint32_t i = 0; i < kGrupo; i++) x[i] = g + i < n ? s[(g + i) * paso] : 0;
        int64_t mejor = LLONG_MAX; int m1 = 0, m2 = 0; uint8_t b[kOctGrupo] = {};
        for (int f = 0; f < 5; f++) for (int d = 0; d <= 12; d++) {
            int h1 = a1, h2 = a2; int64_t e = 0; uint8_t q[kOctGrupo] = {(uint8_t)(f << 4 | d)};
            const int esc = 1 << (12 - d);
            for (uint32_t i = 0; i < kGrupo; i++) {
                const int p = (h1 * kFiltro[f][0] + h2 * kFiltro[f][1] + 32) >> 6, r = x[i] - p;
                const int v = std::clamp(r >= 0 ? (r + esc / 2) / esc : -((-r + esc / 2) / esc), -8, 7);
                const int y = std::clamp(p + v * esc, -32768, 32767); e += (int64_t)(x[i] - y) * (x[i] - y); if (e >= mejor) break;
                h2 = h1; h1 = y; q[2 + i / 2] |= (v & 15) << (i & 1) * 4;
            }
            if (e < mejor) { mejor = e; m1 = h1; m2 = h2; memcpy(b, q, sizeof b); }
        }
        a1 = m1; a2 = m2; memcpy(o, b, sizeof b);
    }
}
bool conviertesonido(const Oct &xwb, const Oct &xsb, const Oct &xgs, Oct &o, std::string &fallo) {
    Banco b; if (!bancoLee(b, xsb, xgs)) { fallo = "no se entiende el banco de sonidos"; return false; }
    if (xwb.size() < 0x60 || memcmp(xwb.data(), "WBND", 4)) { fallo = "no se entiende el banco de ondas"; return false; }
    const uint32_t info = u32(&xwb[12]), fichas = u32(&xwb[20]), datos = u32(&xwb[44]), cuantas = u32(&xwb[info + 4]), tam = u32(&xwb[info + 72]);
    if (tam != 24 || fichas + 24ull * cuantas > xwb.size()) { fallo = "banco de ondas distinto del esperado"; return false; }
    std::set<uint32_t> usadas; for (auto &s : b.sonidos) for (auto &p : s.pistas) usadas.insert(p.onda);
    std::vector<FichaOnda> F(cuantas); std::vector<Oct> D(cuantas); std::map<std::pair<uint64_t, uint32_t>, uint32_t> vistas; std::vector<int> igual(cuantas, -1);
    struct Fuente { const int16_t *s; int c; }; std::vector<Fuente> S(cuantas);
    for (uint32_t i : usadas) {
        if (i >= cuantas) { fallo = "onda que no existe"; return false; }
        const uint8_t *e = &xwb[fichas + 24 * i]; const uint32_t fmt = u32(e + 4), pos = u32(e + 8), n = u32(e + 12); const int canales = fmt >> 2 & 7;
        if ((fmt & 3) || !(fmt >> 31)) { if (i == 92) continue; fallo = "onda con un formato raro"; return false; }  // la 92 (musica vieja, comprimida) no la pide el juego
        if ((uint64_t)datos + pos + n > xwb.size()) { fallo = "banco de ondas incompleto"; return false; }
        const uint8_t *p = &xwb[datos + pos]; uint64_t h = 1469598103934665603ull; for (uint32_t k = 0; k + 8 <= n; k += 8) { uint64_t v; memcpy(&v, p + k, 8); h = (h ^ v) * 1099511628211ull; }
        S[i] = {(const int16_t *)p, canales}; F[i].hz = fmt >> 5 & 0x3ffff; F[i].canales = canales > 1 ? 2 : 1; F[i].muestras = n / 2 / canales;
        auto [it, nueva] = vistas.insert({{h, n}, i}); if (!nueva) igual[i] = it->second;
    }
    std::atomic<uint32_t> sig{0};
    auto faena = [&] { for (uint32_t i; (i = sig++) < cuantas;) if (F[i].muestras && igual[i] < 0) {
        const uint32_t g = (F[i].muestras + kGrupo - 1) / kGrupo, c = F[i].canales; D[i].resize((size_t)g * kOctGrupo * c);
        for (uint32_t k = 0; k < c; k++) {  // las de 6 canales solo llevan sonido en los dos primeros
            std::vector<int16_t> t(F[i].muestras * c); for (uint32_t j = 0; j < F[i].muestras; j++) t[j * c + k] = S[i].s[(size_t)j * S[i].c + k];
            comprime(t.data() + k, F[i].muestras, c, D[i].data() + k * kOctGrupo);
        }
    } };
    std::vector<std::thread> h; for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency() - 1); i++) h.emplace_back(faena);
    for (auto &x : h) x.join();
    uint32_t en = (8 + cuantas * sizeof(FichaOnda) + 31) & ~31u;
    for (uint32_t i = 0; i < cuantas; i++) if (!D[i].empty()) { F[i].pos = en; F[i].n = (uint32_t)D[i].size(); en += F[i].n; }
    for (uint32_t i = 0; i < cuantas; i++) if (igual[i] >= 0) { F[i].pos = F[igual[i]].pos; F[i].n = F[igual[i]].n; }
    o.assign(en, 0); const uint32_t c[2] = {kMagiaSonido, cuantas}; memcpy(&o[0], c, 8); memcpy(&o[8], F.data(), cuantas * sizeof(FichaOnda));
    for (uint32_t i = 0; i < cuantas; i++) if (!D[i].empty()) memcpy(&o[F[i].pos], D[i].data(), D[i].size());
    return true;
}
