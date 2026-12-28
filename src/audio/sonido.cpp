#include "audio/sonido.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "audio/banco.h"
#include "audio/formato.h"
#include "datos/paquete.h"
#include "rt/plataforma.h"

bool sonidoCuenta = false;
static Banco banco; static std::vector<FichaOnda> fichas; static bool abierto;
static Trozos *archivo; static uint64_t base;

// ---- ondas: las cortas, enteras en memoria; las largas se van leyendo mientras suenan ----
constexpr uint32_t kLarga = 1200 * 1024, kTrozo = 32 * 1024, kAnillo = 4 * kTrozo;
static std::vector<uint8_t *> cortas; static std::vector<std::atomic<uint8_t>> lista; static std::vector<uint32_t> orden; static size_t porOrden; static std::atomic<int> octetos{0};
struct Flujo {
    std::atomic<int> uso{0};  // 0 libre, 1 en marcha, 2 el juego ya no lo quiere
    std::atomic<uint32_t> escrito{0}, leido{0}; std::atomic<bool> fin{false};
    uint32_t onda = 0, pos = 0; bool bucle = false; uint8_t *b = nullptr;
};
static Flujo flujos[8];

// ---- voces: el juego las prepara (est 0 a 1), la mezcla las termina (est 3) y el juego las recoge ----
struct Voz {
    std::atomic<int> est{0}; std::atomic<bool> corta{false}, pausa{false}; std::atomic<float> gi{0}, gd{0}, ci{0}, cd{0}, paso{1};  // de cada canal propio a cada altavoz
    uint32_t onda = 0; bool bucle = false, eco = false, bajo = false; float corte = 0; int flujo = -1; int turno = 0;
    // solo de la mezcla
    bool nueva = true; uint32_t grupo = 0, dado = 0; int h[2][2] = {}; float fr = 0; int hay = 0; float a[4] = {}; float z[2][2] = {}; int16_t s[(1024 * 4 + 64) * 2];
};
constexpr int kVoces = 40; static Voz voces[kVoces]; static int turno; static std::atomic<int> publicado{0};  // la mezcla solo ve lo que empezo en cuadros ya cerrados: lo de un mismo cuadro arranca a la vez
static std::atomic<int> tarde{0}, sonando{0}, mezcladas{0};

bool sonidoAbre() {
    if (abierto) return true;
    std::vector<uint8_t> sb, gs; uint32_t n; uint8_t c[8];
    if (!paqueteLee("content/audio/sound bank.xsb", sb) || !paqueteLee("content/audio/lawriesxact.xgs", gs) || !bancoLee(banco, sb, gs)) { anota("AVISO: datos.pak no trae el sonido: hay que volver a crearlo"); return false; }
    archivo = paqueteSitio("content/audio/sonidos.bin", base, n); if (!archivo || !leeTrozo(archivo, base, c, 8)) { anota("AVISO: faltan las ondas en datos.pak"); return false; }
    uint32_t h[2]; memcpy(h, c, 8); if (h[0] != kMagiaSonido || h[1] > 4096) { anota("ERROR: sonidos de otra version"); return false; }
    fichas.resize(h[1]); if (!leeTrozo(archivo, base + 8, fichas.data(), h[1] * sizeof(FichaOnda))) return false;
    cortas.assign(h[1], nullptr); lista = std::vector<std::atomic<uint8_t>>(h[1]); uint32_t tot = 0;
    for (uint32_t i = 0; i < h[1]; i++) if (fichas[i].n && fichas[i].n <= kLarga) { orden.push_back(i); tot += fichas[i].n; }
    std::sort(orden.begin(), orden.end(), [](uint32_t a, uint32_t b) { return fichas[a].pos < fichas[b].pos; });
    for (auto &f : flujos) f.b = (uint8_t *)malloc(kAnillo);
    for (auto &o : fichas) if (o.n && (o.pos + (uint64_t)o.n > n || !o.hz || o.canales < 1 || o.canales > 2)) { anota("ERROR: sonidos.bin roto"); return false; }
    anota("sonido: %d avisos, %d ondas cortas (%.1f MiB)", (int)banco.avisos.size(), (int)orden.size(), tot / 1048576.0);
    std::atomic_thread_fence(std::memory_order_release); return abierto = true;
}
bool sonidoCarga() {
    if (!abierto) return false;
    Flujo *f = nullptr; uint32_t peor = kAnillo - kTrozo + 1;
    for (auto &x : flujos) {
        const int u = x.uso.load(std::memory_order_acquire); if (u == 2) { x.uso = 0; continue; }
        if (u == 1 && !x.fin) { const uint32_t q = x.escrito - x.leido.load(std::memory_order_acquire); if (q < peor) { peor = q; f = &x; } }
    }
    if (f && (peor < 2 * kTrozo || porOrden >= orden.size() || peor <= kAnillo - kTrozo)) {
        const FichaOnda &o = fichas[f->onda]; const uint32_t e = f->escrito % kAnillo, n = std::min({kTrozo, o.n - f->pos, kAnillo - e});
        if (!leeTrozo(archivo, base + o.pos + f->pos, f->b + e, n)) { memset(f->b + e, 0, n); tarde++; }
        f->pos += n; f->escrito.store(f->escrito + n, std::memory_order_release);
        if (f->pos >= o.n) { f->pos = 0; if (!f->bucle) f->fin = true; }
        return true;
    }
    if (porOrden >= orden.size()) return false;
    const uint32_t i = orden[porOrden++]; const FichaOnda &o = fichas[i];
    for (size_t k = porOrden - 1; k-- > 0 && fichas[orden[k]].pos == o.pos;) if (cortas[orden[k]]) { cortas[i] = cortas[orden[k]]; lista[i].store(1, std::memory_order_release); return true; }  // la misma onda dos veces
    uint8_t *p = (uint8_t *)malloc(o.n);
    if (p && leeTrozo(archivo, base + o.pos, p, o.n)) { cortas[i] = p; octetos += (int)o.n; lista[i].store(1, std::memory_order_release); } else { free(p); tarde++; }
    return true;
}

// ---- mezcla ----
static inline void grupo(const uint8_t *b, int *h, int16_t *s, int paso) {
    const int f = std::min(b[0] >> 4, 4), d = 12 - std::min(b[0] & 15, 12), c1 = kFiltro[f][0], c2 = kFiltro[f][1]; int h1 = h[0], h2 = h[1];
    for (int i = 0; i < (int)kGrupo; i++) {
        const int q = b[2 + (i >> 1)], v = (int)((uint32_t)(i & 1 ? q >> 4 : q & 15) << 28) >> 28;
        int y = v * (1 << d) + ((h1 * c1 + h2 * c2 + 32) >> 6); y = y < -32768 ? -32768 : y > 32767 ? 32767 : y;
        h2 = h1; h1 = y; s[i * paso] = (int16_t)y;
    }
    h[0] = h1; h[1] = h2;
}
// Deja al menos "pide" muestras en v.s. Falso: la onda se acabo. Si la lectura va tarde, "falta" y silencio.
static bool llena(Voz &v, int pide, bool &falta) {
    const FichaOnda &o = fichas[v.onda]; const int c = (int)o.canales; Flujo *f = v.flujo >= 0 ? &flujos[v.flujo] : nullptr;
    const uint8_t *m = nullptr; if (!f) { if (!lista[v.onda].load(std::memory_order_acquire)) { falta = true; return true; } m = cortas[v.onda]; }
    while (v.hay < pide) {
        if (v.dado >= o.muestras) { if (!v.bucle) return v.hay > 0; v.dado = v.grupo = 0; memset(v.h, 0, sizeof v.h); }
        const uint8_t *b;
        if (f) { const uint32_t l = f->leido; if (f->escrito.load(std::memory_order_acquire) - l < kOctGrupo * c) { falta = true; return true; } b = f->b + l % kAnillo; }
        else b = m + v.grupo * kOctGrupo * c;
        for (int k = 0; k < c; k++) grupo(b + k * kOctGrupo, v.h[k], v.s + v.hay * c + k, c);
        if (f) f->leido.store(f->leido + kOctGrupo * c, std::memory_order_release);
        const uint32_t u = std::min<uint32_t>(kGrupo, o.muestras - v.dado); v.grupo++; v.dado += u; v.hay += (int)u;
    }
    return true;
}
// Eco de la sala del original (una reverberacion larga y tenue): cuatro retardos cruzados.
static struct { float l[4][2048]; int p = 0; float z[4] = {}; } sala;
static void eco(const float *e, float *d, int n) {
    static const int kL[4] = {1499, 1693, 1867, 1999};
    for (int i = 0; i < n; i++) {
        float x[4]; for (int k = 0; k < 4; k++) { sala.z[k] += (sala.l[k][(sala.p - kL[k]) & 2047] - sala.z[k]) * .55f; x[k] = sala.z[k]; }
        const float s = (x[0] + x[1] + x[2] + x[3]) * .5f; for (int k = 0; k < 4; k++) sala.l[k][sala.p] = e[i] + (x[k] - s) * .93f;
        sala.p = (sala.p + 1) & 2047; d[i * 2] += (x[0] + x[2]) * .09f; d[i * 2 + 1] += (x[1] + x[3]) * .09f;
    }
}
static inline float mayor(const float *g) { return std::max(std::max(g[0], g[1]), std::max(g[2], g[3])); }
static inline uint32_t sitioDe(const Voz &v) { return v.dado >= (uint32_t)v.hay ? v.dado - v.hay : v.dado + fichas[v.onda].muestras - v.hay; }
static void acabada(Voz &v) { v.est.store(3, std::memory_order_release); }
constexpr float kInaudible = .002f;  // -54 dB: no merece la pena descodificarla, solo llevar la cuenta de por donde va
void mezcla(int16_t *sale, int n) {
    static float d[2048 + 8], e[1024]; static int colaEco = 0; memset(d, 0, sizeof(float) * 2 * n); bool hayEco = false; memset(e, 0, sizeof(float) * n);
    struct Turno { Voz *v; float g[4], a[4]; uint32_t pf, pos; bool jefe; int lider; }; static Turno t[kVoces]; const int hasta = publicado.load(std::memory_order_acquire); int m = 0, hechas = 0, cuantas = 0;
    for (auto &v : voces) {
        if (v.est.load(std::memory_order_acquire) != 1 || v.turno > hasta) continue;
        cuantas++;
        const FichaOnda &o = fichas[v.onda]; const bool corta = v.corta, pausa = v.pausa;
        float g[4] = {v.gi, v.gd, v.ci, v.cd};  // izq->izq, izq->der, der->izq, der->der
        if (corta || pausa) g[0] = g[1] = g[2] = g[3] = 0;
        if (v.nueva) { v.nueva = false; v.grupo = v.dado = 0; v.hay = 0; v.fr = 0; memset(v.h, 0, sizeof v.h); memset(v.z, 0, sizeof v.z); if (!pausa) memcpy(v.a, g, sizeof g); else memset(v.a, 0, sizeof v.a); }
        if (mayor(v.a) == 0) { if (corta) { acabada(v); continue; } if (pausa) continue; }
        const uint32_t pf = (uint32_t)(std::min(std::max(v.paso * o.hz / kSalida, .05f), 3.9f) * 65536.f);
        if (v.flujo < 0 && !corta && !pausa && mayor(g) < kInaudible && mayor(v.a) < kInaudible) {
            const uint32_t p = (uint32_t)(v.fr * 65536.f) + n * pf; uint32_t x = sitioDe(v) + (p >> 16);
            if (x >= o.muestras) { if (!v.bucle) { acabada(v); continue; } x %= o.muestras; }
            v.grupo = x / kGrupo; v.dado = v.grupo * kGrupo; v.hay = 0; v.fr = (float)(x - v.dado) + (p & 65535) / 65536.f; memset(v.h, 0, sizeof v.h); memcpy(v.a, g, sizeof g); continue;
        }
        Turno &q = t[m]; q.v = &v; q.pf = pf; q.pos = sitioDe(v) + (uint32_t)v.fr; q.jefe = true; q.lider = m; memcpy(q.g, g, sizeof g); memcpy(q.a, v.a, sizeof g);
        // La misma onda en el mismo punto (muchas lamparas iguales zumbando): se descodifica una vez y se suman los volumenes.
        if (v.flujo < 0) for (int i = 0; i < m; i++) if (t[i].jefe && t[i].v->flujo < 0 && t[i].v->onda == v.onda && t[i].pf == pf && t[i].pos == q.pos && t[i].v->bucle == v.bucle && t[i].v->bajo == v.bajo && t[i].v->eco == v.eco && std::fabs((t[i].v->fr - (int)t[i].v->fr) - (v.fr - (int)v.fr)) < 1e-3f) {
            for (int k = 0; k < 4; k++) { t[i].g[k] += q.g[k]; t[i].a[k] += q.a[k]; }
            q.jefe = false; q.lider = i; break;
        }
        m++;
    }
    for (int w = 0; w < m; w++) {
        Voz &v = *t[w].v;
        if (!t[w].jefe) {  // va con otra: queda en el mismo punto que ella
            const Voz &l = *t[t[w].lider].v; v.grupo = l.grupo; v.dado = l.dado; v.hay = l.hay; v.fr = l.fr; memcpy(v.h, l.h, sizeof v.h); memcpy(v.z, l.z, sizeof v.z); memcpy(v.s, l.s, sizeof(int16_t) * l.hay * fichas[v.onda].canales);
            memcpy(v.a, t[w].g, sizeof v.a); if (v.corta || l.est.load(std::memory_order_relaxed) == 3) acabada(v);
            continue;
        }
        hechas++;
        const FichaOnda &o = fichas[v.onda]; const int c = (int)o.canales; const float *g = t[w].g, *a = t[w].a; const uint32_t pf = t[w].pf; uint32_t p = (uint32_t)(v.fr * 65536.f);
        bool falta = false; const int pide = (int)((p + (uint64_t)n * pf) >> 16) + 2; const bool sigue = llena(v, pide, falta);
        float propio[4] = {v.gi, v.gd, v.ci, v.cd}; if (v.corta || v.pausa) memset(propio, 0, sizeof propio);
        if (falta) { if (v.dado || v.grupo) tarde++; if (v.hay < 2) { if (v.corta) acabada(v); continue; } }
        const int x1 = v.hay >= pide ? n : (int)std::min<int64_t>(n, std::max<int64_t>(0, (((int64_t)(v.hay - 1) << 16) - p + pf - 1) / pf));
        float da[4]; const float kn = 1.f / (32768.f * n); for (int k = 0; k < 4; k++) da[k] = (g[k] - a[k]) * kn;
        float a0 = a[0] / 32768.f, a1 = a[1] / 32768.f, a2 = a[2] / 32768.f, a3 = a[3] / 32768.f; const float kf = 1.f / 65536.f;
        float *const ec = v.eco ? e : nullptr; hayEco |= v.eco;
        if (v.bajo) {
            const float alfa = 1.f - std::exp(-6.2831853f * v.corte / kSalida);
            for (int i = 0; i < x1; i++, p += pf) {
                const int16_t *s = v.s + (p >> 16) * c; const float q = (p & 65535) * kf; float x = s[0] + (s[c] - s[0]) * q, y = c == 2 ? s[1] + (s[3] - s[1]) * q : 0;
                v.z[0][0] += (x - v.z[0][0]) * alfa; v.z[0][1] += (v.z[0][0] - v.z[0][1]) * alfa; x = v.z[0][1]; v.z[1][0] += (y - v.z[1][0]) * alfa; v.z[1][1] += (v.z[1][0] - v.z[1][1]) * alfa; y = v.z[1][1];
                const float l = x * a0 + y * a2, r = x * a1 + y * a3; d[i * 2] += l; d[i * 2 + 1] += r; if (ec) ec[i] += l + r;
                a0 += da[0]; a1 += da[1]; a2 += da[2]; a3 += da[3];
            }
        } else if (c == 2) {
            for (int i = 0; i < x1; i++, p += pf) {
                const int16_t *s = v.s + (p >> 16) * 2; const float q = (p & 65535) * kf, x = s[0] + (s[2] - s[0]) * q, y = s[1] + (s[3] - s[1]) * q, l = x * a0 + y * a2, r = x * a1 + y * a3;
                d[i * 2] += l; d[i * 2 + 1] += r; if (ec) ec[i] += l + r;
                a0 += da[0]; a1 += da[1]; a2 += da[2]; a3 += da[3];
            }
        } else {
            for (int i = 0; i < x1; i++, p += pf) {
                const int16_t *s = v.s + (p >> 16); const float q = (p & 65535) * kf, x = s[0] + (s[1] - s[0]) * q, l = x * a0, r = x * a1;
                d[i * 2] += l; d[i * 2 + 1] += r; if (ec) ec[i] += l + r;
                a0 += da[0]; a1 += da[1];
            }
        }
        const bool corta = v.corta && mayor(propio) == 0; memcpy(v.a, propio, sizeof propio);
        const int quita = std::min<int>(p >> 16, v.hay); v.fr = (float)((p >> 16) - quita) + (p & 65535) * kf; v.hay -= quita; memmove(v.s, v.s + quita * c, sizeof(int16_t) * v.hay * c);
        if (corta || !sigue || (!falta && !v.bucle && v.dado >= o.muestras && v.hay < 2)) acabada(v);
    }
    if (hayEco) colaEco = 5 * kSalida;
    if (colaEco > 0) { eco(e, d, n); colaEco -= n; }
    for (int i = 0; i < n * 2; i++) { const float x = d[i] * 32767.f; sale[i] = (int16_t)(x < -32768.f ? -32768.f : x > 32767.f ? 32767.f : x); }
    sonando = cuantas; mezcladas = hechas;
}
EstadoSonido sonidoEstado() { int f = 0; for (auto &x : flujos) f += x.uso == 1; return {sonando, mezcladas, f, tarde.exchange(0), octetos, abierto && porOrden >= orden.size()}; }

// ---- avisos del juego ----
struct VozJ { int v; int pista; float db; float tono; };
struct AvisoJ {
    int def = -1, est = 3, sonido = -1; bool vivo = false, sitio = false; float var[kVariables]; float pan = .5f; int cuadro = 0, soltado = 0, orden = 0; float entra = 0, sale = 0; std::vector<VozJ> voces;
};
static std::vector<AvisoJ> avisos(1); static float global_[kVariables]; static float volCat[16]; static bool pausaCat[16]; static std::vector<int> ultima; static bool puesto;
static uint32_t semilla = 2463534242u;  // azar propio: no toca el del juego
static uint32_t azarS() { semilla ^= semilla << 13; semilla ^= semilla >> 17; semilla ^= semilla << 5; return semilla; }
static float entre(float a, float b) { return a + (b - a) * (azarS() & 0xffff) / 65535.f; }
static void prepara() {
    if (puesto) return;
    puesto = true;
    for (size_t i = 0; i < banco.variables.size(); i++) global_[i] = banco.variables[i].ini;
    for (auto &x : volCat) x = 1;
    ultima.assign(banco.avisos.size(), -1);
}
static int variableDe(const std::string &n) { for (size_t i = 0; i < banco.variables.size(); i++) if (banco.variables[i].nombre == n) return (int)i; return -1; }
static float acota(int v, float x) { const Variable &d = banco.variables[v]; return std::min(std::max(x, d.min), d.max); }
int categoriaDe(const std::string &n) { for (size_t i = 0; i < banco.categorias.size(); i++) if (banco.categorias[i] == n) return (int)i; return 0; }
static bool dentro(int c, int de) { return de == 0 || c == de; }  // la 0 (Global) contiene a las demas

static void ajusta(AvisoJ &a) {  // volumen, tono y reparto de cada voz segun las curvas del original
    const Sonido &s = banco.sonidos[a.sonido]; const int cat = s.categoria;
    float fundido = 1; const float t = (float)a.cuadro * (1000.f / 60);
    if (a.entra > 0 && t < a.entra) fundido = t / a.entra;
    if (a.est == 2 && a.sale > 0) fundido *= std::max(0.f, 1 - a.soltado * (1000.f / 60) / a.sale);
    auto suma = [&](const std::vector<int> &l, float &db, float &tono) {
        for (int i : l) {
            const Curva &c = banco.curvas[i]; float x = c.variable == V_SOLTAR ? (a.est == 2 ? a.soltado * (1000.f / 60) : 0) : a.var[c.variable];
            if (banco.variables[c.variable].nombre == "Time") x = global_[c.variable];
            const float y = curvaEn(c, x); if (c.que == 0) db += y / 100; else if (c.que == 1) tono += y;
        }
    };
    float db = s.db + banco.dbCategoria[cat] + banco.dbCategoria[0], tono = (float)s.tono; suma(s.curvas, db, tono);
    for (auto &x : a.voces) {
        Voz &v = voces[x.v]; float d = db + x.db, p = tono + x.tono; suma(s.pistas[x.pista].curvas, d, p);
        const float g = d < -90 ? 0 : std::pow(10.f, d / 20) * fundido * volCat[cat] * (cat ? volCat[0] : 1); const bool mono = fichas[v.onda].canales == 1;
        if (a.sitio) { v.gi = g * (1 - a.pan); v.gd = g * a.pan; v.ci = g * (1 - a.pan); v.cd = g * a.pan; }
        else { v.gi = g; v.gd = mono ? g : 0; v.ci = 0; v.cd = g; }
        v.paso = std::exp2(p / 1200); v.pausa = pausaCat[cat] || pausaCat[0];
    }
}
static void corta(AvisoJ &a) { for (auto &x : a.voces) voces[x.v].corta = true; a.est = 3; }
static void suelta(AvisoJ &a) {  // parar "como se escribio": con su desvanecido, si lo tiene
    if (a.est != 1) return;
    float fin = banco.avisos[a.def].sale; bool curva = false; const Sonido &s = banco.sonidos[a.sonido];
    auto mira = [&](const std::vector<int> &l) { for (int i : l) if (banco.curvas[i].variable == V_SOLTAR) { curva = true; fin = std::max(fin, banco.curvas[i].p.back().first); } };
    mira(s.curvas); for (auto &p : s.pistas) mira(p.curvas);
    if (fin <= 0) { corta(a); return; }
    a.est = 2; a.soltado = 0; a.sale = curva ? -fin : fin;  // negativo: la bajada la hace la curva
}
int avisoNuevo(const std::string &n) {
    if (!abierto) return 1;  // sin sonido: un aviso mudo para todos
    prepara(); auto d = banco.nombres.find(n); if (d == banco.nombres.end()) return 0;
    size_t i = 1; while (i < avisos.size() && (avisos[i].vivo || avisos[i].est == 1 || avisos[i].est == 2 || !avisos[i].voces.empty())) i++;
    if (i == avisos.size()) avisos.emplace_back();
    AvisoJ &a = avisos[i]; a.def = d->second; a.est = 0; a.sonido = -1; a.vivo = true; a.sitio = false; a.pan = .5f; a.voces.clear();
    for (size_t k = 0; k < banco.variables.size(); k++) a.var[k] = banco.variables[k].ini;
    return (int)i;
}
void avisoSuelta(int c) { if (abierto) avisos[c].vivo = false; }
int avisoEstado(int c) { return abierto ? avisos[c].est : 3; }
void avisoVariable(int c, const std::string &n, float v) { if (!abierto) return; const int i = variableDe(n); if (i >= 0) avisos[c].var[i] = acota(i, v); }
void variableGlobal(const std::string &n, float v) { if (!abierto) return; prepara(); const int i = variableDe(n); if (i >= 0) global_[i] = acota(i, v); }
void avisoSitio(int c, float ex, float ey, float ez, float ox, float oy, float oz) {
    if (!abierto) return;
    AvisoJ &a = avisos[c]; const float x = ex - ox, y = ey - oy, z = ez - oz, h = std::sqrt(x * x + z * z); a.sitio = true;
    a.pan = h > 0 ? .5f + std::atan2(x, std::fabs(z)) / 3.14159265f : .5f; a.var[V_DISTANCIA] = acota(V_DISTANCIA, std::sqrt(h * h + y * y));
}
static int eligeOpcion(int def, const AvisoJ &a) {
    const Aviso &d = banco.avisos[def]; std::vector<int> cual; std::vector<float> peso; float tot = 0, x = 0;
    if (d.rango && d.variable >= 0) x = banco.variables[d.variable].nombre == "Time" ? global_[d.variable] : a.var[d.variable];
    for (size_t i = 0; i < d.ops.size(); i++) {
        const Opcion &o = d.ops[i]; if (d.rango && d.variable >= 0 && (x < o.a || x > o.b)) continue;
        const float w = d.rango || d.ops.size() == 1 ? 1 : std::max(0.f, o.b - o.a); cual.push_back((int)i); peso.push_back(w); tot += w;
    }
    if (cual.empty()) return -1;
    int &u = ultima[def], r = 0;
    if (d.modo <= 1) r = u < 0 && d.modo == 1 ? (int)(azarS() % cual.size()) : (u + 1) % (int)cual.size();
    else for (int vez = 0; vez < 8; vez++) {
        float t = entre(0, tot); r = 0; while (r + 1 < (int)cual.size() && (t -= peso[r]) > 0) r++;
        if (d.modo == 2 || cual.size() == 1 || r != u) break;
    }
    u = r; return cual[r];
}
void avisoToca(int c) {
    if (!abierto) return;
    if (avisos[c].est != 0) return;
    const int def = avisos[c].def; const Aviso &d = banco.avisos[def]; static int cuenta = 0;
    const int op = eligeOpcion(def, avisos[c]);
    if (sonidoCuenta) for (auto &x : banco.nombres) if (x.second == def) anota("suena %s (opcion %d)%s", x.first.c_str(), op, op < 0 ? ": ninguna vale" : "");
    if (op < 0) { avisos[c].est = 3; return; }
    int iguales = 0, vieja = -1; for (size_t i = 1; i < avisos.size(); i++) if (avisos[i].def == def && avisos[i].est == 1) { iguales++; if (vieja < 0 || avisos[i].orden < avisos[vieja].orden) vieja = (int)i; }
    if (iguales >= d.limite) { if (d.alLlenar < 2 || vieja < 0) { avisos[c].est = 3; return; } if (d.sale) { suelta(avisos[vieja]); } else corta(avisos[vieja]); }
    AvisoJ &a = avisos[c]; a.sonido = d.ops[op].sonido; a.est = 1; a.cuadro = a.soltado = 0; a.orden = ++cuenta; a.entra = d.entra; a.sale = 0;
    const Sonido &s = banco.sonidos[a.sonido];
    int libres = 0, vj = -1; for (int i = 0; i < kVoces; i++) if (voces[i].est == 0) libres++; else if (!voces[i].bucle && voces[i].est == 1 && !voces[i].corta && (vj < 0 || voces[i].turno < voces[vj].turno)) vj = i;
    if (libres < 12 && vj >= 0) voces[vj].corta = true;  // siempre queda sitio para lo nuevo: se va lo mas viejo
    for (size_t p = 0; p < s.pistas.size(); p++) {
        const PistaS &t = s.pistas[p]; if (t.onda >= fichas.size() || !fichas[t.onda].n) continue;
        int i = 0; while (i < kVoces && voces[i].est.load(std::memory_order_acquire) != 0) i++;
        if (i == kVoces) break;
        Voz &v = voces[i]; v.onda = t.onda; v.bucle = t.bucle; v.eco = s.eco && s.categoria != 2; v.bajo = t.bajo; v.corte = t.corte; v.flujo = -1; v.corta = false; v.nueva = true; v.turno = ++turno;
        if (fichas[t.onda].n > kLarga) {
            int f = 0; while (f < 8 && flujos[f].uso.load(std::memory_order_acquire) != 0) f++;
            if (f == 8) { anota("AVISO: demasiadas musicas a la vez"); continue; }
            Flujo &x = flujos[f]; x.onda = t.onda; x.pos = 0; x.bucle = t.bucle; x.fin = false; x.escrito = 0; x.leido = 0; x.uso.store(1, std::memory_order_release); v.flujo = f;
        }
        a.voces.push_back({i, (int)p, t.db + (t.varVol ? entre(t.vol[0], t.vol[1]) : 0), t.varTono ? entre((float)t.tono[0], (float)t.tono[1]) : 0});
    }
    ajusta(a); for (auto &x : a.voces) voces[x.v].est.store(1, std::memory_order_release);
}
void avisoPara(int c, bool ya) { if (!abierto) return; AvisoJ &a = avisos[c]; if (a.est == 0) a.est = 3; else if (ya) { if (a.est != 3) corta(a); } else suelta(a); }
void categoria(int c, int que, float v) {
    if (!abierto) return;
    prepara();
    if (que == 3) volCat[c] = v; else if (que == 1 || que == 2) pausaCat[c] = que == 1;
    else for (auto &a : avisos) if (a.sonido >= 0 && (a.est == 1 || a.est == 2) && dentro(banco.sonidos[a.sonido].categoria, c)) { if (que == 4) corta(a); else suelta(a); }
}
void sonidoPublica() { publicado.store(turno, std::memory_order_release); }
void sonidoCuadro() {
    if (!abierto) return;
    prepara();
    for (auto &a : avisos) {
        if (a.voces.empty()) { if (a.est == 1 || a.est == 2) a.est = 3; continue; }
        for (size_t i = 0; i < a.voces.size();) {
            Voz &v = voces[a.voces[i].v];
            if (v.est.load(std::memory_order_acquire) == 3) { if (v.flujo >= 0) flujos[v.flujo].uso.store(2, std::memory_order_release); v.est.store(0, std::memory_order_release); a.voces.erase(a.voces.begin() + i); } else i++;
        }
        if (a.voces.empty()) { a.est = 3; continue; }
        if (a.est == 3) continue;
        const int cat = banco.sonidos[a.sonido].categoria; if (!(pausaCat[cat] || pausaCat[0])) { a.cuadro++; if (a.est == 2) a.soltado++; }
        if (a.est == 2 && a.soltado * (1000.f / 60) >= std::fabs(a.sale)) { corta(a); continue; }
        ajusta(a);
    }
}
