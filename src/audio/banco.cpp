#include "audio/banco.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
struct Lector {
    const std::vector<uint8_t> &b; size_t p; bool mal = false;
    template <class T> T v() { T x{}; if (p + sizeof(T) > b.size()) { mal = true; return x; } memcpy(&x, &b[p], sizeof(T)); p += sizeof(T); return x; }
    int u8() { return v<uint8_t>(); } int u16() { return v<uint16_t>(); } int s16() { return v<int16_t>(); } uint32_t u32() { return v<uint32_t>(); } float f() { return v<float>(); }
    std::string s() { std::string r; while (p < b.size() && b[p]) r += (char)b[p++]; p++; return r; }
};
float decibelios(int v) { return v ? (3969.f * std::log10(v / 28240.f) + 8715.f) / 100.f : -96.f; }
}
float curvaEn(const Curva &c, float x) {
    if (x <= c.p[0].first) return c.p[0].second;
    for (size_t i = 1; i < c.p.size(); i++) if (x <= c.p[i].first) { const auto &a = c.p[i - 1], &d = c.p[i]; return a.second + (d.second - a.second) * (x - a.first) / std::max(d.first - a.first, 1e-6f); }
    return c.p.back().second;
}
bool bancoLee(Banco &b, const std::vector<uint8_t> &xsb, const std::vector<uint8_t> &xgs) {
    if (xgs.size() < 0x4d || xsb.size() < 0x8a || memcmp(xgs.data(), "XGSF", 4) || memcmp(xsb.data(), "SDBK", 4)) return false;
    Lector g{xgs, 0x13}; const int nCat = g.u16(), nVar = g.u16(); g.u16(); g.u16(); const int nCur = g.u16(); g.u16(); g.u16();
    uint32_t s[12]; for (auto &x : s) x = g.u32();  // categorias, variables, -, orden, -, orden, nombres de categorias, nombres de variables, curvas
    g.p = s[0]; for (int i = 0; i < nCat; i++) { g.p += 8; b.dbCategoria.push_back(decibelios(g.u8())); g.u8(); }
    g.p = s[6]; for (int i = 0; i < nCat; i++) b.categorias.push_back(g.s());
    g.p = s[1]; for (int i = 0; i < nVar; i++) { g.u8(); Variable v; v.ini = g.f(); v.min = g.f(); v.max = g.f(); b.variables.push_back(v); }
    g.p = s[7]; for (auto &v : b.variables) v.nombre = g.s();
    std::map<uint32_t, int> cur; g.p = s[8];
    for (int i = 0; i < nCur; i++) { cur[(uint32_t)g.p] = i; Curva c; c.variable = g.u16(); const int n = g.u8(); c.que = g.u16(); for (int k = 0; k < n; k++) { const float x = g.f(), y = g.f(); g.u8(); c.p.push_back({x, y}); } if (c.p.empty() || c.variable >= nVar) return false; b.curvas.push_back(c); }
    if (g.mal || nVar > kVariables) return false;

    Lector l{xsb, 0x13}; const int simples = l.u16(), compuestos = l.u16(); l.u16(); l.u16(); l.u8(); const int nSon = l.u16(); l.u16(); l.u16();
    uint32_t t[10]; for (auto &x : t) x = l.u32();  // simples, compuestos, nombres, -, variaciones, -, bancos, -, orden, sonidos
    auto lista = [&](std::vector<int> &v) { for (int n = l.u8(); n > 0 && !l.mal; n--) { auto c = cur.find(l.u32()); if (c != cur.end()) v.push_back(c->second); } };
    std::map<uint32_t, int> son; l.p = t[9];
    for (int i = 0; i < nSon && !l.mal; i++) {
        const size_t ini = l.p; son[(uint32_t)ini] = i; Sonido x; const int f = l.u8(); x.categoria = l.u16(); x.db = decibelios(l.u8()); x.tono = l.s16(); l.u8(); const size_t fin = ini + l.u16(); x.eco = f & 16;
        PistaS nada{0, 0, false, false, 0, {0, 0}, {0, 0}, false, false, {}}; x.pistas.assign(f & 1 ? l.u8() : 1, nada);
        if (!(f & 1)) { x.pistas[0].onda = l.u16(); l.u8(); }
        if (f & 14) { const size_t q = l.p; const int n = l.u16(); if (f & 2) lista(x.curvas); if (f & 4) for (auto &p : x.pistas) lista(p.curvas); l.p = q + n; }
        if (f & 16) { const size_t q = l.p; const int n = l.u16(); l.p = q + n; }
        if (f & 1) for (auto &p : x.pistas) {
            p.db = decibelios(l.u8()); const uint32_t donde = l.u32(); const int filtro = l.u8(); l.u8(); p.corte = (float)l.u16(); p.bajo = (filtro & 7) == 1; const size_t vuelve = l.p;
            l.p = donde; if (l.u8() != 1) return false;  // en este juego cada pista lleva un solo suceso: tocar una onda
            const int que = l.u32() & 31; l.p += 4; if (que != 1 && que != 4) return false;
            p.onda = l.u16(); l.u8(); p.bucle = l.u8() == 255; l.p += 4;
            if (que == 4) { p.tono[0] = l.s16(); p.tono[1] = l.s16(); p.vol[0] = decibelios(l.u8()); p.vol[1] = decibelios(l.u8()); l.p += 16; const int v = l.u16(); p.varTono = v & 0x1000; p.varVol = v & 0x2000; }
            l.p = vuelve;
        }
        b.sonidos.push_back(x); l.p = fin;
    }
    auto sonido = [&](uint32_t d) { auto x = son.find(d); if (x == son.end()) { l.mal = true; return 0; } return x->second; };
    for (int i = 0; i < simples + compuestos && !l.mal; i++) {
        l.p = i < simples ? t[0] + 5 * i : t[1] + 15 * (i - simples); Aviso a; const int f = l.u8(); const uint32_t d = l.u32();
        if (i >= simples) { l.u32(); a.limite = l.u8(); a.entra = l.u16(); a.sale = l.u16(); a.alLlenar = l.u8() >> 3; }
        if (f & 4) a.ops.push_back({sonido(d), 0, 0});
        else {
            l.p = d; const int n = l.u16(), m = l.u16(); l.u16(); a.variable = l.s16(); a.modo = m & 7; const int tipo = m >> 3 & 7;
            if (tipo != 1 && tipo != 3) return false;
            a.rango = tipo == 3;
            for (int k = 0; k < n; k++) { const int x = sonido(l.u32()); if (a.rango) { const float lo = l.f(), hi = l.f(); l.u32(); a.ops.push_back({x, lo, hi}); } else { const int lo = l.u8(), hi = l.u8(); a.ops.push_back({x, (float)lo, (float)hi}); } }
        }
        b.avisos.push_back(a);
    }
    l.p = t[2]; for (int i = 0; i < simples + compuestos; i++) b.nombres[l.s()] = i;
    return !l.mal;
}
