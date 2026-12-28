// Convertidor: de la copia de Trash TV del usuario saca un unico archivo datos.pak para la Vita.
// Uso: convierte <carpeta del juego> <datos.pak>. No cambia nada en la carpeta del juego.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "convierte/sonido.h"
#include "datos/paquete.h"

namespace fs = std::filesystem;
using Oct = std::vector<uint8_t>;
static const double kEscala = 544.0 / 768.0;  // el juego dibuja a 768 de alto; la Vita, a 544

static bool lee(const fs::path &r, Oct &b) {
    FILE *f = _wfopen(r.wstring().c_str(), L"rb"); if (!f) return false;
    _fseeki64(f, 0, SEEK_END); b.resize((size_t)_ftelli64(f)); _fseeki64(f, 0, SEEK_SET);
    const bool ok = fread(b.data(), 1, b.size(), f) == b.size(); fclose(f); return ok;
}
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void mete(Oct &o, uint32_t v) { o.insert(o.end(), (uint8_t *)&v, (uint8_t *)&v + 4); }

// ---- compresion por bloques de 4x4: 4 u 8 veces menos memoria ----
struct Col { float r, g, b; };
static int a565(const Col &c) { auto q = [](float v, int m) { return (int)std::clamp(std::lround(v * m / 255.f), 0l, (long)m); }; return q(c.r, 31) << 11 | q(c.g, 63) << 5 | q(c.b, 31); }
static void de565(int v, int *c) { int r = v >> 11, g = v >> 5 & 63, b = v & 31; c[0] = r << 3 | r >> 2; c[1] = g << 2 | g >> 4; c[2] = b << 3 | b >> 2; }
static int elige(const uint8_t *p, int a, int b, uint32_t &ind) {
    int c[4][3]; de565(a, c[0]); de565(b, c[1]);
    for (int i = 0; i < 3; i++) { c[2][i] = (2 * c[0][i] + c[1][i]) / 3; c[3][i] = (c[0][i] + 2 * c[1][i]) / 3; }
    int tot = 0; ind = 0;
    for (int i = 0; i < 16; i++) {
        int m = 1 << 30, q = 0;
        for (int k = 0; k < 4; k++) { const int x = p[i * 4] - c[k][0], y = p[i * 4 + 1] - c[k][1], z = p[i * 4 + 2] - c[k][2], e = 3 * x * x + 6 * y * y + z * z; if (e < m) { m = e; q = k; } }
        tot += m; ind |= (uint32_t)q << 2 * i;
    }
    return tot;
}
static void bloqueColor(const uint8_t *p, uint8_t *o) {
    float m[3] = {}; for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) m[k] += p[i * 4 + k] / 16.f;
    float cv[6] = {}; for (int i = 0; i < 16; i++) { const float r = p[i * 4] - m[0], g = p[i * 4 + 1] - m[1], b = p[i * 4 + 2] - m[2]; cv[0] += r * r; cv[1] += r * g; cv[2] += r * b; cv[3] += g * g; cv[4] += g * b; cv[5] += b * b; }
    float v[3] = {.9f, 1, .7f};
    for (int i = 0; i < 8; i++) { const float x = v[0] * cv[0] + v[1] * cv[1] + v[2] * cv[2], y = v[0] * cv[1] + v[1] * cv[3] + v[2] * cv[4], z = v[0] * cv[2] + v[1] * cv[4] + v[2] * cv[5], n = std::max({std::fabs(x), std::fabs(y), std::fabs(z)}); if (n < 1e-6f) break; v[0] = x / n; v[1] = y / n; v[2] = z / n; }
    int lo = 0, hi = 0; float a = 1e30f, b = -1e30f;
    for (int i = 0; i < 16; i++) { const float d = p[i * 4] * v[0] + p[i * 4 + 1] * v[1] + p[i * 4 + 2] * v[2]; if (d < a) { a = d; lo = i; } if (d > b) { b = d; hi = i; } }
    auto C = [&](int i) { return Col{(float)p[i * 4], (float)p[i * 4 + 1], (float)p[i * 4 + 2]}; };
    int c0 = a565(C(hi)), c1 = a565(C(lo)); uint32_t ind; int e = elige(p, c0, c1, ind);
    for (int v2 = 0; v2 < 3 && e; v2++) {  // reajusta los dos extremos al reparto elegido
        static const float w[4] = {1, 0, 2 / 3.f, 1 / 3.f};
        float aa = 0, ab = 0, bb = 0, x[3] = {}, y[3] = {};
        for (int i = 0; i < 16; i++) { const float f = w[ind >> 2 * i & 3], g = 1 - f; aa += f * f; ab += f * g; bb += g * g; for (int k = 0; k < 3; k++) { x[k] += f * p[i * 4 + k]; y[k] += g * p[i * 4 + k]; } }
        const float d = aa * bb - ab * ab; if (std::fabs(d) < 1e-5f) break;
        float q[2][3]; for (int k = 0; k < 3; k++) { q[0][k] = std::clamp((x[k] * bb - y[k] * ab) / d, 0.f, 255.f); q[1][k] = std::clamp((y[k] * aa - x[k] * ab) / d, 0.f, 255.f); }
        const int n0 = a565({q[0][0], q[0][1], q[0][2]}), n1 = a565({q[1][0], q[1][1], q[1][2]}); uint32_t i2; const int e2 = elige(p, n0, n1, i2);
        if (e2 >= e) break;
        e = e2; c0 = n0; c1 = n1; ind = i2;
    }
    if (c0 < c1) { std::swap(c0, c1); ind ^= 0x55555555; } else if (c0 == c1) ind = 0;
    o[0] = (uint8_t)c0; o[1] = (uint8_t)(c0 >> 8); o[2] = (uint8_t)c1; o[3] = (uint8_t)(c1 >> 8); memcpy(o + 4, &ind, 4);
}
static void bloqueAlfa(const uint8_t *p, uint8_t *o) {
    int lo = 255, hi = 0; for (int i = 0; i < 16; i++) { lo = std::min<int>(lo, p[i * 4 + 3]); hi = std::max<int>(hi, p[i * 4 + 3]); }
    o[0] = (uint8_t)hi; o[1] = (uint8_t)lo; uint64_t b = 0;
    if (hi > lo) {
        int a[8] = {hi, lo}; for (int i = 1; i < 7; i++) a[i + 1] = ((7 - i) * hi + i * lo) / 7;
        for (int i = 0; i < 16; i++) { int m = 999, q = 0; for (int k = 0; k < 8; k++) { const int e = std::abs(p[i * 4 + 3] - a[k]); if (e < m) { m = e; q = k; } } b |= (uint64_t)q << 3 * i; }
    }
    for (int i = 0; i < 6; i++) o[2 + i] = (uint8_t)(b >> 8 * i);
}
static Oct comprime(const Oct &p, int w, int h, bool alfa) {
    Oct o((size_t)(w / 4) * (h / 4) * (alfa ? 16 : 8)); uint8_t *d = o.data();
    for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4) {
        uint8_t b[64]; for (int j = 0; j < 4; j++) memcpy(b + j * 16, &p[((size_t)(y + j) * w + x) * 4], 16);
        if (alfa) { bloqueAlfa(b, d); d += 8; }
        bloqueColor(b, d); d += 8;
    }
    return o;
}

// ---- imagenes ----
static Oct encoge(const uint8_t *s, int w, int h, int a, int b) {  // media de area: los colores ya vienen multiplicados por la transparencia
    std::vector<float> t((size_t)a * h * 4); Oct o((size_t)a * b * 4);
    auto eje = [](int n, int m, int i, int &x0, int &x1) { const double k = (double)n / m; x0 = (int)std::floor(i * k); x1 = std::min(n, (int)std::ceil((i + 1) * k)); return k; };
    for (int i = 0; i < a; i++) {
        int x0, x1; const double k = eje(w, a, i, x0, x1);
        for (int y = 0; y < h; y++) for (int c = 0; c < 4; c++) { double v = 0; for (int x = x0; x < x1; x++) v += s[((size_t)y * w + x) * 4 + c] * (std::min<double>(x + 1, (i + 1) * k) - std::max<double>(x, i * k)); t[((size_t)y * a + i) * 4 + c] = (float)(v / k); }
    }
    for (int j = 0; j < b; j++) {
        int y0, y1; const double k = eje(h, b, j, y0, y1);
        for (int x = 0; x < a * 4; x++) { double v = 0; for (int y = y0; y < y1; y++) v += t[(size_t)y * a * 4 + x] * (std::min<double>(y + 1, (j + 1) * k) - std::max<double>(y, j * k)); o[(size_t)j * a * 4 + x] = (uint8_t)std::clamp(std::lround(v / k), 0l, 255l); }
    }
    return o;
}
static Oct rellena(const uint8_t *s, int w, int h, int a, int b) {  // completa el ancho y el alto repitiendo el borde
    Oct o((size_t)a * b * 4);
    for (int y = 0; y < b; y++) for (int x = 0; x < a; x++) memcpy(&o[((size_t)y * a + x) * 4], s + ((size_t)std::min(y, h - 1) * w + std::min(x, w - 1)) * 4, 4);
    return o;
}
static bool imagen(const std::string &nombre, const Oct &x, Oct &o, int &tipo) {
    if (x.size() < 20 || memcmp(x.data(), "XNB", 3) || x[10] != 1) return false;
    size_t p = 11; uint32_t l = x[p++]; if (l & 128) l = (l & 127) | x[p++] << 7;
    if (std::string((const char *)&x[p], l).find("Texture2DReader") == std::string::npos) return false;
    p += l + 4 + 2; if (p + 20 > x.size() || u32(&x[p])) return false;
    const int w = (int)u32(&x[p + 4]), h = (int)u32(&x[p + 8]); p += 20; if (p + (size_t)w * h * 4 > x.size()) return false;
    const uint8_t *s = &x[p]; const size_t n = (size_t)w * h;
    std::unordered_map<uint32_t, int> cual; bool opaca = true;
    for (size_t i = 0; i < n; i++) { const uint32_t c = u32(s + i * 4); if (cual.size() <= 256) cual.emplace(c, (int)cual.size()); if (s[i * 4 + 3] != 255) opaca = false; }
    int a = w, b = h, pw = w, ph = h; Oct t; const uint8_t *q = s; Oct datos; int f;
    const bool ruido = nombre.find("noise") != std::string::npos;  // el ruido se lee punto a punto: no se toca
    if (cual.size() == 1) { a = b = pw = ph = 8; t.resize(256); for (int i = 0; i < 64; i++) memcpy(&t[i * 4], s, 4); datos = t; f = I_RGBA; }
    else if (cual.size() <= 256) {  // pocos colores: paleta, sin perder nada
        pw = (w + 7) & ~7; t = rellena(q, w, h, pw, ph); std::vector<uint32_t> pal(256); for (auto &c : cual) pal[c.second] = c.first;
        datos.resize(1024 + (size_t)pw * ph); memcpy(datos.data(), pal.data(), 1024);
        for (size_t i = 0; i < (size_t)pw * ph; i++) datos[1024 + i] = (uint8_t)cual[u32(&t[i * 4])];
        f = I_PALETA;
    } else if (n < 64 * 64 || (ruido && n <= 1024 * 1024)) { datos.assign(s, s + n * 4); f = I_RGBA; }
    else {
        if (n >= 256 * 256 && !ruido && nombre.find("videos") == std::string::npos) { a = (int)std::lround(w * kEscala); b = (int)std::lround(h * kEscala); t = encoge(s, w, h, a, b); q = t.data(); }
        pw = (a + 3) & ~3; ph = (b + 3) & ~3; Oct r = rellena(q, a, b, pw, ph);
        datos = comprime(r, pw, ph, !opaca); f = opaca ? I_DXT1 : I_DXT5;
    }
    if (cual.size() == 1) { a = w; b = h; }  // color liso: la proporcion da igual
    o.clear(); mete(o, kMagiaImagen); mete(o, w); mete(o, h); mete(o, cual.size() == 1 ? pw : a); mete(o, cual.size() == 1 ? ph : b); mete(o, pw); mete(o, ph); mete(o, f); mete(o, (uint32_t)datos.size());
    o.insert(o.end(), datos.begin(), datos.end()); tipo = f; return true;
}

int wmain(int n, wchar_t **v) {
    if (n < 3) { puts("Uso: convierte <carpeta del juego> <datos.pak>"); return 1; }
    const fs::path juego = v[1], sal = v[2];
    if (!fs::exists(juego / "Content") || !fs::exists(juego / "TrashTV.exe")) { puts("Esa carpeta no parece la de Trash TV (faltan Content o TrashTV.exe)."); return 1; }
    std::vector<std::pair<std::string, fs::path>> L;
    for (auto &e : fs::recursive_directory_iterator(juego / "Content")) if (e.is_regular_file()) {
        std::string r = fs::relative(e.path(), juego).generic_string(); for (char &c : r) c = (char)tolower((unsigned char)c);
        const std::string x = e.path().extension().string();
        if (x == ".xwb") continue;  // las ondas se convierten aparte
        if ( r.rfind("content/shaders/", 0) == 0 || x == ".wmv") continue;  // los videos van aparte
        L.push_back({r, e.path()});
    }
    std::sort(L.begin(), L.end()); L.push_back({"content/audio/sonidos.bin", {}});
    fs::path tmp = sal; tmp += ".nuevo";
    FILE *f = _wfopen(tmp.wstring().c_str(), L"wb"); if (!f) { puts("No se puede escribir el archivo de salida."); return 1; }
    std::vector<uint64_t> pos(L.size()); std::vector<uint32_t> tam(L.size()); uint64_t en = 32; Oct cero(32); fwrite(cero.data(), 1, 32, f);
    std::mutex m; std::atomic<size_t> sig{0}; std::atomic<bool> mal{false}; std::map<int, std::pair<int, uint64_t>> cuenta;
    auto faena = [&] {
        for (size_t i; !mal && (i = sig++) < L.size();) {
            i = L.size() - 1 - i;  // el sonido, que es lo mas largo, primero
            Oct x, o; int t = -1;
            if (L[i].second.empty()) {
                Oct sb, gs; std::string e; const fs::path a = juego / "Content" / "Audio";
                if (!lee(a / "Wave Bank.xwb", x) || !lee(a / "Sound Bank.xsb", sb) || !lee(a / "LawriesXACT.xgs", gs)) e = "faltan archivos en Content/Audio"; else conviertesonido(x, sb, gs, o, e);
                if (!e.empty()) { printf("ERROR en el sonido: %s\n", e.c_str()); mal = true; return; }
                t = 9;
            } else if (!lee(L[i].second, x)) { mal = true; return; }
            else if (!imagen(L[i].first, x, o, t)) o.swap(x);
            std::lock_guard<std::mutex> g(m);
            pos[i] = en; tam[i] = (uint32_t)o.size(); o.resize((o.size() + 15) & ~(size_t)15); if (fwrite(o.data(), 1, o.size(), f) != o.size()) mal = true;
            en += o.size(); cuenta[t].first++; cuenta[t].second += o.size();
        }
    };
    std::vector<std::thread> h; for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency() - 1); i++) h.emplace_back(faena);
    for (auto &x : h) x.join();
    Oct ind; for (size_t i = 0; i < L.size(); i++) { mete(ind, (uint32_t)(pos[i] >> 4)); mete(ind, tam[i]); mete(ind, (uint32_t)L[i].first.size()); ind.insert(ind.end(), L[i].first.begin(), L[i].first.end()); }
    if (fwrite(ind.data(), 1, ind.size(), f) != ind.size()) mal = true;
    uint32_t c[8] = {kMagiaPaquete, kVersionPaquete, (uint32_t)L.size(), (uint32_t)(en >> 4), (uint32_t)ind.size()};
    fseek(f, 0, SEEK_SET); if (fwrite(c, 1, 32, f) != 32) mal = true;
    if (fclose(f)) mal = true;
    if (mal) { puts("ERROR: no se pudo leer o escribir algun archivo."); fs::remove(tmp); return 1; }
    fs::rename(tmp, sal);
    static const char *const nom[] = {"tal cual", "color completo", "paleta", "comprimida", "comprimida con transparencia"};
    for (auto &x : cuenta) printf("%-30s %5d archivos %7.1f MiB\n", x.first == 9 ? "sonido" : nom[x.first + 1], x.second.first, x.second.second / 1048576.0);
    printf("Listo: %.1f MiB\n", (en + ind.size()) / 1048576.0);
    return 0;
}
