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
#ifdef __ARM_NEON
#include <arm_neon.h>
#define ACOTA16(y) __builtin_arm_ssat(y, 16)
#else
#define ACOTA16(y) ((y) < -32768 ? -32768 : (y) > 32767 ? 32767 : (y))
#endif

bool sonidoCuenta = false;
static Banco banco; static std::vector<FichaOnda> fichas; static bool abierto;
static Trozos *archivo; static uint64_t base;

// ---- ondas: las cortas, enteras en memoria y ya descomprimidas; las largas se van leyendo mientras suenan ----
constexpr uint32_t kLarga = 1200 * 1024, kTrozo = 32 * 1024, kAnillo = 4 * kTrozo;
static std::vector<int16_t *> cortas; static std::vector<std::atomic<uint8_t>> lista; static std::vector<uint32_t> orden; static size_t porOrden; static std::atomic<int> octetos{0};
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
static inline void grupo(const uint8_t *b, int *h, int16_t *s, int paso) {
    const int f = std::min(b[0] >> 4, 4), d = 12 - std::min(b[0] & 15, 12), c1 = kFiltro[f][0], c2 = kFiltro[f][1]; int h1 = h[0], h2 = h[1];
    b += 2;
    for (int i = 0; i < (int)kGrupo; i += 2, b++, s += 2 * paso) {  // de dos en dos: h2 y h1 se turnan sin copiarse
        const int q = *b; int y = ((int)((uint32_t)q << 28) >> 28) * (1 << d) + ((h1 * c1 + h2 * c2 + 32) >> 6); h2 = ACOTA16(y); s[0] = (int16_t)h2;
        y = ((int)((uint32_t)q << 24) >> 28) * (1 << d) + ((h2 * c1 + h1 * c2 + 32) >> 6); h1 = ACOTA16(y); s[paso] = (int16_t)h1;
    }
    h[0] = h1; h[1] = h2;
}
// Descomprimir en cada repeticion era lo que mas costaba: se hace una vez, al cargar. Tras el final va el primer punto, para dar la vuelta sin mirar.
static int16_t *descomprime(const uint8_t *b, const FichaOnda &o) {
    const uint32_t c = o.canales, gs = std::min<uint32_t>((o.muestras + kGrupo - 1) / kGrupo, o.n / (kOctGrupo * c));
    int16_t *p = (int16_t *)calloc((size_t)std::max<uint32_t>(o.muestras, gs * kGrupo) + 4, 2 * c); if (!p) return nullptr;
    int h[2][2] = {}; for (uint32_t k = 0; k < gs; k++) for (uint32_t i = 0; i < c; i++) grupo(b + (k * c + i) * kOctGrupo, h[i], p + k * kGrupo * c + i, (int)c);
    memcpy(p + (size_t)o.muestras * c, p, 2 * c); return p;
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
    std::vector<uint8_t> b(o.n); int16_t *p = leeTrozo(archivo, base + o.pos, b.data(), o.n) ? descomprime(b.data(), o) : nullptr;
    if (p) { cortas[i] = p; octetos += (int)(o.muestras * o.canales * 2); lista[i].store(1, std::memory_order_release); } else tarde++;
    return true;
}

// ---- mezcla ----
// Las que se leen de la tarjeta: deja al menos "pide" muestras en v.s. Falso: la onda se acabo. Si la lectura va tarde, "falta" y silencio.
static bool llena(Voz &v, int pide, bool &falta) {
    const FichaOnda &o = fichas[v.onda]; const int c = (int)o.canales; Flujo *f = &flujos[v.flujo];
    while (v.hay < pide) {
        if (v.dado >= o.muestras) { if (!v.bucle) return v.hay > 0; v.dado = v.grupo = 0; memset(v.h, 0, sizeof v.h); }
        const uint32_t l = f->leido; if (f->escrito.load(std::memory_order_acquire) - l < kOctGrupo * c) { falta = true; return true; }
        for (int k = 0; k < c; k++) grupo(f->b + l % kAnillo + k * kOctGrupo, v.h[k], v.s + v.hay * c + k, c);
        f->leido.store(l + kOctGrupo * c, std::memory_order_release);
        const uint32_t u = std::min<uint32_t>(kGrupo, o.muestras - v.dado); v.grupo++; v.dado += u; v.hay += (int)u;
    }
    return true;
}
// Eco de la sala del original (una reverberacion larga y tenue): cuatro retardos cruzados. Va sin agudos, asi que se calcula uno de cada dos puntos.
static struct { float l[1024][4]; int p = 0, fase = 0; float z[4] = {}, ent = 0, ant[2] = {}, act[2] = {}; } sala;
static void eco(const float *e, float *d, int n) {
    static const int kL[4] = {750, 846, 934, 1000};
#ifdef __ARM_NEON
    float32x4_t z = vld1q_f32(sala.z); float32x2_t ant = vld1_f32(sala.ant), act = vld1_f32(sala.act);
#endif
    for (int i = 0; i < n; i++) {
        if (!sala.fase) {
            sala.fase = 1; sala.ent = e[i];
#ifdef __ARM_NEON
            vst1_f32(d + i * 2, vmla_n_f32(vld1_f32(d + i * 2), act, .09f));
#else
            d[i * 2] += sala.act[0] * .09f; d[i * 2 + 1] += sala.act[1] * .09f;
#endif
            continue;
        }
        sala.fase = 0; const float x0 = (sala.ent + e[i]) * .5f; const int p = sala.p; sala.p = (p + 1) & 1023;
#ifdef __ARM_NEON
        float32x4_t x = vdupq_n_f32(0);
        x = vld1q_lane_f32(&sala.l[(p - kL[0]) & 1023][0], x, 0); x = vld1q_lane_f32(&sala.l[(p - kL[1]) & 1023][1], x, 1); x = vld1q_lane_f32(&sala.l[(p - kL[2]) & 1023][2], x, 2); x = vld1q_lane_f32(&sala.l[(p - kL[3]) & 1023][3], x, 3);
        z = vmlaq_n_f32(z, vsubq_f32(x, z), .8f); const float32x2_t par = vadd_f32(vget_low_f32(z), vget_high_f32(z)), s = vmul_n_f32(vpadd_f32(par, par), .5f);  // par: (0+2, 1+3)
        vst1q_f32(sala.l[p], vmlaq_n_f32(vdupq_n_f32(x0), vsubq_f32(z, vdupq_lane_f32(s, 0)), .93f));
        ant = act; act = par; vst1_f32(d + i * 2, vmla_n_f32(vld1_f32(d + i * 2), vadd_f32(ant, act), .045f));
#else
        float x[4]; for (int k = 0; k < 4; k++) { sala.z[k] += (sala.l[(p - kL[k]) & 1023][k] - sala.z[k]) * .8f; x[k] = sala.z[k]; }
        const float s = (x[0] + x[1] + x[2] + x[3]) * .5f; for (int k = 0; k < 4; k++) sala.l[p][k] = x0 + (x[k] - s) * .93f;
        for (int k = 0; k < 2; k++) { sala.ant[k] = sala.act[k]; sala.act[k] = x[k] + x[k + 2]; d[i * 2 + k] += (sala.ant[k] + sala.act[k]) * .045f; }
#endif
    }
#ifdef __ARM_NEON
    vst1q_f32(sala.z, z); vst1_f32(sala.ant, ant); vst1_f32(sala.act, act);
#endif
}

// Suma a la entrada del eco (en mono y con decimales) lo que va acumulado de las voces con eco.
static void entradaEco(const int32_t *acc, float *e, int n) {
    int i = 0; constexpr float k = 1.f / (512.f * 32768.f);
#ifdef __ARM_NEON
    for (; i + 4 <= n; i += 4) { const int32x4x2_t a = vld2q_s32(acc + 2 * i); vst1q_f32(e + i, vmlaq_n_f32(vld1q_f32(e + i), vcvtq_f32_s32(vaddq_s32(a.val[0], a.val[1])), k)); }
#endif
    for (; i < n; i++) e[i] += (float)(acc[2 * i] + acc[2 * i + 1]) * k;
}

// ---- el grueso de la mezcla, con enteros de 16 bits: la Vita hace ocho a la vez ----
// Estira una onda (c canales) a paso pf. Las versiones sencillas (PC y los picos) dan exactamente lo mismo que las rapidas.
static void estira1(const int16_t *o, int c, uint32_t p, uint32_t pf, int i, int n, int16_t *s) {
    for (p += (uint32_t)i * pf; i < n; i++, p += pf) {
        const int16_t *q = o + (p >> 16) * c; const int f = (p & 65535) >> 1;
        for (int k = 0; k < c; k++) s[i * c + k] = (int16_t)(q[k] + 2 * ((((q[k + c] - q[k]) >> 1) * f) >> 15));
    }
}
static void estira(const int16_t *o, int c, uint32_t p, uint32_t pf, int n, int16_t *s) {
    int i = 0;
#ifdef __ARM_NEON
    const uint32_t p4[4] = {p, p + pf, p + 2 * pf, p + 3 * pf}; uint32x4_t vp = vld1q_u32(p4); const uint32x4_t salto = vdupq_n_u32(4 * pf); uint32_t q = p;
    for (; i + 4 <= n; i += 4) {
        const int16x4_t f = vreinterpret_s16_u16(vshr_n_u16(vmovn_u32(vp), 1)); vp = vaddq_u32(vp, salto);
        const uint32_t i0 = q >> 16, i1 = (q + pf) >> 16, i2 = (q + 2 * pf) >> 16, i3 = (q + 3 * pf) >> 16; q += 4 * pf;
        if (c == 2) {
            const int32x2x2_t a = vtrn_s32(vreinterpret_s32_s16(vld1_s16(o + 2 * i0)), vreinterpret_s32_s16(vld1_s16(o + 2 * i1))), b = vtrn_s32(vreinterpret_s32_s16(vld1_s16(o + 2 * i2)), vreinterpret_s32_s16(vld1_s16(o + 2 * i3)));
            const int16x8_t x = vreinterpretq_s16_s32(vcombine_s32(a.val[0], b.val[0])), y = vreinterpretq_s16_s32(vcombine_s32(a.val[1], b.val[1])); const int16x4x2_t ff = vzip_s16(f, f);
            const int16x8_t m = vqdmulhq_s16(vhsubq_s16(y, x), vcombine_s16(ff.val[0], ff.val[1])); vst1q_s16(s + 2 * i, vaddq_s16(x, vaddq_s16(m, m)));
        } else {
            int16x4x2_t g = {{vdup_n_s16(0), vdup_n_s16(0)}}; g = vld2_lane_s16(o + i0, g, 0); g = vld2_lane_s16(o + i1, g, 1); g = vld2_lane_s16(o + i2, g, 2); g = vld2_lane_s16(o + i3, g, 3);
            const int16x4_t m = vqdmulh_s16(vhsub_s16(g.val[1], g.val[0]), f); vst1_s16(s + i, vadd_s16(g.val[0], vadd_s16(m, m)));
        }
    }
#endif
    estira1(o, c, p, pf, i, n, s);
}
// Suma n cuadros al acumulador. g: volumen (izq->izq, izq->der, der->izq, der->der) en 1/2^28, que cambia dg cada cuatro cuadros. acc va en 1/512 de la salida.
static void acumula1(const int16_t *s, int c, int i, int n, const int32_t *g, const int32_t *dg, int32_t *acc) {
    for (; i < n; i++) {
        int v[4]; for (int k = 0; k < 4; k++) v[k] = (g[k] + (i >> 2) * dg[k]) >> 16;
        if (c == 2) { const int x = s[2 * i], y = s[2 * i + 1]; acc[2 * i] += ((x * v[0]) >> 3) + ((y * v[2]) >> 3); acc[2 * i + 1] += ((y * v[3]) >> 3) + ((x * v[1]) >> 3); }
        else { acc[2 * i] += (s[i] * v[0]) >> 3; acc[2 * i + 1] += (s[i] * v[1]) >> 3; }
    }
}
static void acumula(const int16_t *s, int c, int n, const int32_t *g, const int32_t *dg, int32_t *acc) {
    int i = 0;
#ifdef __ARM_NEON
    const int uno = c == 2 ? 3 : 1;  // que volumen lleva el segundo de cada pareja
    const int32_t a4[4] = {g[0], g[uno], g[0], g[uno]}, da4[4] = {dg[0], dg[uno], dg[0], dg[uno]}, b4[4] = {g[2], g[1], g[2], g[1]}, db4[4] = {dg[2], dg[1], dg[2], dg[1]};
    int32x4_t a = vld1q_s32(a4), b = vld1q_s32(b4); const int32x4_t da = vld1q_s32(da4), db = vld1q_s32(db4); const bool cruzado = c == 2 && (g[1] || g[2] || dg[1] || dg[2]);
    for (; i + 4 <= n; i += 4) {
        const int16x4_t va = vshrn_n_s32(a, 16); a = vaddq_s32(a, da); int16x4_t x0, x1;
        if (c == 2) { const int16x8_t x = vld1q_s16(s + 2 * i); x0 = vget_low_s16(x); x1 = vget_high_s16(x); }
        else { const int16x4_t m = vld1_s16(s + i); const int16x4x2_t z = vzip_s16(m, m); x0 = z.val[0]; x1 = z.val[1]; }
        int32x4_t l = vsraq_n_s32(vld1q_s32(acc + 2 * i), vmull_s16(x0, va), 3), h = vsraq_n_s32(vld1q_s32(acc + 2 * i + 4), vmull_s16(x1, va), 3);
        if (cruzado) { const int16x4_t vb = vshrn_n_s32(b, 16); b = vaddq_s32(b, db); l = vsraq_n_s32(l, vmull_s16(vrev32_s16(x0), vb), 3); h = vsraq_n_s32(h, vmull_s16(vrev32_s16(x1), vb), 3); }
        vst1q_s32(acc + 2 * i, l); vst1q_s32(acc + 2 * i + 4, h);
    }
#endif
    acumula1(s, c, i, n, g, dg, acc);
}
float sonidoPrueba() {  // pruebas: la version rapida contra la sencilla; devuelve la mayor diferencia (0: identicas)
    static int16_t o[8200], s[2][1606]; static int32_t acc[2][1606]; float peor = 0; uint32_t z = 1; for (auto &x : o) x = (int16_t)((z = z * 1664525 + 1013904223) >> 16);
    for (int c = 1; c <= 2; c++) for (uint32_t pf : {30000u, 60211u, 65536u, 200000u}) for (int n : {803, 6, 1}) {
        memset(s, 0, sizeof s); memset(acc, 0, sizeof acc); estira1(o, c, 12345, pf, 0, n, s[0]); estira(o, c, 12345, pf, n, s[1]);
        const int32_t g[4] = {4000 << 16, 1100 << 16, 900 << 16, 6000 << 16}, dg[4] = {-7 << 12, 5 << 12, 3 << 12, -9 << 12};
        acumula1(s[0], c, 0, n, g, dg, acc[0]); acumula(s[0], c, n, g, dg, acc[1]);
        for (int i = 0; i < n * c; i++) peor = std::max(peor, (float)std::abs(s[0][i] - s[1][i]));
        for (int i = 0; i < n * 2; i++) peor = std::max(peor, (float)std::abs(acc[0][i] - acc[1][i]));
    }
    return peor;
}
// Una onda ya en memoria: deja en s los n cuadros estirados (o apunta "de" a la propia onda si no hay que estirar) y avanza v.dado y frac. Devuelve cuantos salieron.
static int saca(Voz &v, const FichaOnda &o, const int16_t *pcm, uint32_t &frac, uint32_t pf, int n, int16_t *s, const int16_t *&de) {
    const int c = (int)o.canales; const uint32_t fin = v.bucle ? o.muestras : o.muestras - 1; de = s;
    if (pf == 65536 && !frac && v.dado + n <= fin) { de = pcm + (size_t)v.dado * c; v.dado += n; return n; }
    int i = 0;
    while (i < n) {
        if (v.dado >= fin) { if (!v.bucle) break; v.dado %= o.muestras; }
        const int k = (int)std::min<uint64_t>(n - i, (((uint64_t)(fin - v.dado) << 16) - frac + pf - 1) / pf);
        estira(pcm + (size_t)v.dado * c, c, frac, pf, k, s + i * c);
        const uint32_t p = frac + (uint32_t)k * pf; v.dado += p >> 16; frac = p & 65535; i += k;
    }
    if (v.bucle) v.dado %= o.muestras;
    return i;
}
static inline float mayor(const float *g) { return std::max(std::max(g[0], g[1]), std::max(g[2], g[3])); }
static inline uint32_t sitioDe(const Voz &v) { return v.dado >= (uint32_t)v.hay ? v.dado - v.hay : v.dado + fichas[v.onda].muestras - v.hay; }
static void acabada(Voz &v) { v.est.store(3, std::memory_order_release); }
constexpr float kInaudible = .002f;  // -54 dB: no merece la pena descodificarla, solo llevar la cuenta de por donde va
// Dos filtros seguidos que quitan los agudos, para los dos canales a la vez. z: [canal][paso]
static void filtra(float *x, int n, float alfa, float z[2][2]) {
#ifdef __ARM_NEON
    float32x2_t a = {z[0][0], z[1][0]}, b = {z[0][1], z[1][1]};
    for (int i = 0; i < n; i++, x += 2) { a = vmla_n_f32(a, vsub_f32(vld1_f32(x), a), alfa); b = vmla_n_f32(b, vsub_f32(a, b), alfa); vst1_f32(x, b); }
    z[0][0] = vget_lane_f32(a, 0); z[1][0] = vget_lane_f32(a, 1); z[0][1] = vget_lane_f32(b, 0); z[1][1] = vget_lane_f32(b, 1);
#else
    for (int i = 0; i < n; i++) for (int c = 0; c < 2; c++) { float *q = z[c]; q[0] += (x[i * 2 + c] - q[0]) * alfa; q[1] += (q[0] - q[1]) * alfa; x[i * 2 + c] = q[1]; }
#endif
}
static void aplica(const float *x, int n, const float *a, const float *da, float *d, float *ec) {
    float a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3]; int i = 0;
#ifdef __ARM_NEON
    static const float k0123[4] = {0, 1, 2, 3}; const float32x4_t k = vld1q_f32(k0123); float32x4_t v[4], dv[4]; for (int j = 0; j < 4; j++) { v[j] = vmlaq_n_f32(vdupq_n_f32(a[j]), k, da[j]); dv[j] = vdupq_n_f32(4 * da[j]); }
    for (; i + 4 <= n; i += 4) {
        const float32x4x2_t e = vld2q_f32(x + i * 2); float32x4x2_t m = vld2q_f32(d + i * 2);
        const float32x4_t l = vmlaq_f32(vmulq_f32(e.val[0], v[0]), e.val[1], v[2]), r = vmlaq_f32(vmulq_f32(e.val[0], v[1]), e.val[1], v[3]);
        m.val[0] = vaddq_f32(m.val[0], l); m.val[1] = vaddq_f32(m.val[1], r); vst2q_f32(d + i * 2, m); if (ec) vst1q_f32(ec + i, vaddq_f32(vld1q_f32(ec + i), vaddq_f32(l, r)));
        for (int j = 0; j < 4; j++) v[j] = vaddq_f32(v[j], dv[j]);
    }
    a0 = vgetq_lane_f32(v[0], 0); a1 = vgetq_lane_f32(v[1], 0); a2 = vgetq_lane_f32(v[2], 0); a3 = vgetq_lane_f32(v[3], 0);
#endif
    for (; i < n; i++) { const float p = x[i * 2], q = x[i * 2 + 1], l = p * a0 + q * a2, r = p * a1 + q * a3; d[i * 2] += l; d[i * 2 + 1] += r; if (ec) ec[i] += l + r; a0 += da[0]; a1 += da[1]; a2 += da[2]; a3 += da[3]; }
}
uint32_t sonidoPartes[8];  // pruebas: microsegundos en preparar, descomprimir, filtrar, sumar mono, sumar estereo, sala y salida; y cuantas voces filtradas
static int32_t relojP; static inline void parte(int k) { const int32_t h = plataformaMicros(); if (k >= 0) sonidoPartes[k] += (uint32_t)(h - relojP); relojP = h; }
void mezcla(int16_t *sale, int n) {
    parte(-1);
    static float d[2048 + 8], e[1024]; static int32_t acc[2][2048 + 8]; static int16_t estirada[2048 + 16]; static int colaEco = 0; memset(acc[0], 0, sizeof(int32_t) * 2 * n); memset(acc[1], 0, sizeof(int32_t) * 2 * n); memset(d, 0, sizeof(float) * 2 * n); bool hayEco = false; memset(e, 0, sizeof(float) * n);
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
            v.dado = x; v.hay = 0; v.fr = (p & 65535) / 65536.f; memcpy(v.a, g, sizeof g); continue;
        }
        Turno &q = t[m]; q.v = &v; q.pf = pf; q.pos = sitioDe(v) + (uint32_t)v.fr; q.jefe = true; q.lider = m; memcpy(q.g, g, sizeof g); memcpy(q.a, v.a, sizeof g);
        // La misma onda en el mismo punto (muchas lamparas iguales zumbando): se descodifica una vez y se suman los volumenes.
        if (v.flujo < 0) for (int i = 0; i < m; i++) if (t[i].jefe && t[i].v->flujo < 0 && t[i].v->onda == v.onda && t[i].pf == pf && t[i].pos == q.pos && t[i].v->bucle == v.bucle && t[i].v->bajo == v.bajo && t[i].v->eco == v.eco && std::fabs((t[i].v->fr - (int)t[i].v->fr) - (v.fr - (int)v.fr)) < 1e-3f) {
            for (int k = 0; k < 4; k++) { t[i].g[k] += q.g[k]; t[i].a[k] += q.a[k]; }
            q.jefe = false; q.lider = i; break;
        }
        m++;
    }
    parte(0);
    for (int w = 0; w < m; w++) {
        Voz &v = *t[w].v;
        if (!t[w].jefe) {  // va con otra: queda en el mismo punto que ella
            const Voz &l = *t[t[w].lider].v; v.grupo = l.grupo; v.dado = l.dado; v.hay = l.hay; v.fr = l.fr; memcpy(v.h, l.h, sizeof v.h); memcpy(v.z, l.z, sizeof v.z); memcpy(v.s, l.s, sizeof(int16_t) * l.hay * fichas[v.onda].canales);
            memcpy(v.a, t[w].g, sizeof v.a); if (v.corta || l.est.load(std::memory_order_relaxed) == 3) acabada(v);
            continue;
        }
        hechas++;
        const FichaOnda &o = fichas[v.onda]; const int c = (int)o.canales; const float *g = t[w].g, *a = t[w].a; const uint32_t pf = t[w].pf; uint32_t p = (uint32_t)(v.fr * 65536.f);
        float propio[4] = {v.gi, v.gd, v.ci, v.cd}; if (v.corta || v.pausa) memset(propio, 0, sizeof propio);
        const int16_t *de = estirada; int x1; bool sigue;
        if (v.flujo < 0) {
            if (!lista[v.onda].load(std::memory_order_acquire)) { if (v.dado) tarde++; if (v.corta) acabada(v); continue; }
            x1 = saca(v, o, cortas[v.onda], p, pf, n, estirada, de); v.fr = p * (1.f / 65536.f); sigue = v.bucle || v.dado < o.muestras - 1;
        } else {
            bool falta = false; const int pide = (int)((p + (uint64_t)n * pf) >> 16) + 2; sigue = llena(v, pide, falta); parte(1);
            if (falta) { if (v.dado || v.grupo) tarde++; if (v.hay < 2) { if (v.corta) acabada(v); continue; } }
            x1 = v.hay >= pide ? n : (int)std::min<int64_t>(n, std::max<int64_t>(0, (((int64_t)(v.hay - 1) << 16) - p + pf - 1) / pf));
            estira(v.s, c, p, pf, x1, estirada); p += (uint32_t)x1 * pf;
            const int quita = std::min<int>(p >> 16, v.hay); v.fr = (float)((p >> 16) - quita) + (p & 65535) * (1.f / 65536.f); v.hay -= quita; memmove(v.s, v.s + quita * c, sizeof(int16_t) * v.hay * c);
            sigue = sigue && (falta || v.bucle || v.dado < o.muestras || v.hay >= 2);
        }
        hayEco |= v.eco;
        if (v.bajo) {
            // Los filtrados (pocos) van aparte, con decimales y por pasos.
            static float x[2048 + 8]; if (c == 2) for (int i = 0; i < x1 * 2; i++) x[i] = de[i]; else for (int i = 0; i < x1; i++) { x[2 * i] = de[i]; x[2 * i + 1] = 0; }
            float da[4], vol[4]; const float kn = 1.f / (32768.f * n); for (int k = 0; k < 4; k++) { vol[k] = a[k] / 32768.f; da[k] = (g[k] - a[k]) * kn; }
            filtra(x, x1, 1.f - std::exp(-6.2831853f * v.corte / kSalida), v.z); aplica(x, x1, vol, da, d, v.eco ? e : nullptr);
        } else {
            int32_t vol[4], paso[4]; for (int k = 0; k < 4; k++) { const float de0 = std::min(std::max(a[k] * 4096.f, -32767.f), 32767.f), a1 = std::min(std::max(g[k] * 4096.f, -32767.f), 32767.f); vol[k] = (int32_t)(de0 * 65536.f); paso[k] = (int32_t)((a1 - de0) * (65536.f * 4) / n); }
            acumula(de, c, x1, vol, paso, acc[v.eco]);
        }
        parte(v.bajo ? 2 : c == 1 ? 3 : 4); sonidoPartes[7] += v.bajo;
        const bool corta = v.corta && mayor(propio) == 0; memcpy(v.a, propio, sizeof propio);
        if (corta || !sigue) acabada(v);
    }
    parte(0); if (hayEco) colaEco = 5 * kSalida;
    if (colaEco > 0) { entradaEco(acc[1], e, n); eco(e, d, n); colaEco -= n; }
    parte(5);
    int i = 0;
#ifdef __ARM_NEON
    for (; i + 8 <= n * 2; i += 8) {
        const int32x4_t l = vaddq_s32(vshrq_n_s32(vaddq_s32(vld1q_s32(acc[0] + i), vld1q_s32(acc[1] + i)), 9), vcvtq_s32_f32(vmulq_n_f32(vld1q_f32(d + i), 32767.f))), h = vaddq_s32(vshrq_n_s32(vaddq_s32(vld1q_s32(acc[0] + i + 4), vld1q_s32(acc[1] + i + 4)), 9), vcvtq_s32_f32(vmulq_n_f32(vld1q_f32(d + i + 4), 32767.f)));
        vst1q_s16(sale + i, vcombine_s16(vqmovn_s32(l), vqmovn_s32(h)));
    }
#endif
    for (; i < n * 2; i++) sale[i] = (int16_t)std::min(std::max(((acc[0][i] + acc[1][i]) >> 9) + (int)(d[i] * 32767.f), -32768), 32767);
    parte(6); sonando = cuantas; mezcladas = hechas;
}
EstadoSonido sonidoEstado() { int f = 0; for (auto &x : flujos) f += x.uso == 1; return {sonando, mezcladas, f, tarde.exchange(0), octetos, abierto && porOrden >= orden.size()}; }

// ---- avisos del juego ----
struct VozJ { int v; int pista; float db; float tono; };
struct AvisoJ {
    int def = -1, est = 3, sonido = -1; bool vivo = false, sitio = false, activo = false; float var[kVariables]; float pan = .5f; int cuadro = 0, soltado = 0, orden = 0; float entra = 0, sale = 0; std::vector<VozJ> voces;
};
static std::vector<AvisoJ> avisos(1);
// El juego pide un aviso nuevo casi en cada cuadro y no los suelta hasta que limpia memoria: llega a haber decenas de miles.
// Por eso nada recorre "avisos": solo los que suenan ("activos"), y los huecos libres estan apuntados.
static std::vector<int> activos, huecos; static float global_[kVariables]; static float volCat[16]; static bool pausaCat[16]; static std::vector<int> ultima; static bool puesto;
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
    size_t i; if (huecos.empty()) { i = avisos.size(); avisos.emplace_back(); } else { i = huecos.back(); huecos.pop_back(); }
    AvisoJ &a = avisos[i]; a.def = d->second; a.est = 0; a.sonido = -1; a.vivo = true; a.sitio = false; a.pan = .5f; a.voces.clear();
    for (size_t k = 0; k < banco.variables.size(); k++) a.var[k] = banco.variables[k].ini;
    return (int)i;
}
void avisoSuelta(int c) { if (!abierto || !avisos[c].vivo) return; avisos[c].vivo = false; if (!avisos[c].activo) huecos.push_back(c); }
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
    int iguales = 0, vieja = -1; for (int i : activos) if (avisos[i].def == def && avisos[i].est == 1) { iguales++; if (vieja < 0 || avisos[i].orden < avisos[vieja].orden || (avisos[i].orden == avisos[vieja].orden && i < vieja)) vieja = i; }
    if (iguales >= d.limite) { if (d.alLlenar < 2 || vieja < 0) { avisos[c].est = 3; return; } if (d.sale) { suelta(avisos[vieja]); } else corta(avisos[vieja]); }
    AvisoJ &a = avisos[c]; if (!a.activo) { a.activo = true; activos.push_back(c); }
    a.sonido = d.ops[op].sonido; a.est = 1; a.cuadro = a.soltado = 0; a.orden = ++cuenta; a.entra = d.entra; a.sale = 0;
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
    else for (int i : activos) if (AvisoJ &a = avisos[i]; a.sonido >= 0 && (a.est == 1 || a.est == 2) && dentro(banco.sonidos[a.sonido].categoria, c)) { if (que == 4) corta(a); else suelta(a); }
}
void sonidoPublica() { publicado.store(turno, std::memory_order_release); }
static void avanza(AvisoJ &a) {
    if (a.voces.empty()) { if (a.est == 1 || a.est == 2) a.est = 3; return; }
    for (size_t i = 0; i < a.voces.size();) {
        Voz &v = voces[a.voces[i].v];
        if (v.est.load(std::memory_order_acquire) == 3) { if (v.flujo >= 0) flujos[v.flujo].uso.store(2, std::memory_order_release); v.est.store(0, std::memory_order_release); a.voces.erase(a.voces.begin() + i); } else i++;
    }
    if (a.voces.empty()) { a.est = 3; return; }
    if (a.est == 3) return;
    const int cat = banco.sonidos[a.sonido].categoria; if (!(pausaCat[cat] || pausaCat[0])) { a.cuadro++; if (a.est == 2) a.soltado++; }
    if (a.est == 2 && a.soltado * (1000.f / 60) >= std::fabs(a.sale)) { corta(a); return; }
    ajusta(a);
}
void sonidoCuadro() {
    if (!abierto) return;
    prepara();
    size_t quedan = 0;
    for (int c : activos) {
        AvisoJ &a = avisos[c]; avanza(a);
        if (a.voces.empty() && a.est != 1 && a.est != 2) { a.activo = false; if (!a.vivo) huecos.push_back(c); } else activos[quedan++] = c;
    }
    activos.resize(quedan);
}
