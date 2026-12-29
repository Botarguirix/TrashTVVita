// Dibujo con OpenGL: imagenes, lienzos, tandas de cuadros, efectos y letras. El mismo codigo en PC y en la Vita (vitaGL).
#include "grafica/pinta.h"

#include <strings.h>
#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

#include "datos/paquete.h"
#include "grafica/atajo.h"
#include "grafica/efectos.h"
#include "grafica/foto.h"
#include <unordered_map>
#include "grafica/gl.h"
#include "rt/plataforma.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include "../../third_party/stb_truetype.h"
#pragma GCC diagnostic pop

PintaCuenta pintaCuenta;
struct Imagen { int w = 0, h = 0, pw = 0, ph = 0, m = -1, tipo = 0; float iw = 0, ih = 0;  // iw, ih: de medida del juego a parte de la imagen guardada
    GLuint id = 0, marco = 0; bool viva = false, lienzo = false, conserva = false, limpiar = false, basto = false, mitad = false; uint32_t color = 0; std::string ruta; int veces = 1; std::vector<uint8_t> negro; };
static std::vector<Imagen> imgs(1);
static std::vector<int> libres;
static int panA, panB, virA = 1024, virB = 768;  // pantalla real y la que cree tener el juego
static float escala = 1;
static double bytes;
static int actual = 0;                            // lienzo en uso; 0: pantalla
static int uniTex[8], uniMue[8] = {1, 3, 3, 3, 3, 3, 3, 3};
static bool atado, panLimpiar; static uint32_t panColor;  // el lienzo no se pone (ni se borra) hasta que se pinta algo: cambiar de lienzo cuesta 1-2 ms en la Vita
static std::vector<GLuint> marcosLibres; static int marcos;
#ifndef VITA
static GLuint marcoPan, texPan;  // en PC la pantalla es otro lienzo, para poder leerla aunque la ventana no se vea
#endif

// ---- programas ----
static const char *const kVert = "attribute vec2 pos;\nattribute vec2 uv;\nattribute vec4 col;\nuniform vec4 esc;\nvarying vec2 vUv;\nvarying vec4 vCol;\n"
    "void main() {\ngl_Position = vec4(pos * esc.xy + esc.zw, 0.0, 1.0);\nvUv = uv;\nvCol = col;\n}\n";
static const char *const kLiso = "uniform sampler2D s0;\nvarying vec2 vUv;\nvarying vec4 vCol;\nvoid main() {\ngl_FragColor = texture2D(s0, vUv) * vCol;\n}\n";
struct Prog { GLuint id = 0; GLint esc = -1, c[32]; float puesta[4] = {}; };
static Prog llano, liso;
static std::map<const EfectoDef *, Prog> progs;
struct Efecto { const EfectoDef *d; std::vector<std::vector<float>> v; std::vector<const float *> p; bool vivo; };
static std::vector<Efecto> efectos(1);
static const char *const kLlano = "uniform sampler2D s0;\nvarying vec2 vUv;\nvoid main() {\ngl_FragColor = texture2D(s0, vUv);\n}\n", *const kVertLlano = "attribute vec2 pos;\nattribute vec2 uv;\nattribute vec4 col;\nuniform vec4 esc;\nvarying vec2 vUv;\nvoid main() {\ngl_Position = vec4(pos * esc.xy + esc.zw, 0.0, 1.0);\nvUv = uv;\n}\n";
static GLuint enUso = 0;

static GLuint sombra(GLenum t, const char *s) {
    GLuint h = glCreateShader(t); glShaderSource(h, 1, &s, nullptr); glCompileShader(h);
    GLint ok = 0; glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { char b[1200] = ""; glGetShaderInfoLog(h, sizeof b, nullptr, b); anota("ERROR: programa grafico sin compilar: %s", b); }
    return h;
}
#ifdef VITA  // compilar cuesta 0,5-1 s por programa en la Vita: la primera vez se guardan hechos
static std::string sitio(uint32_t k, GLenum t) { char n[80]; snprintf(n, sizeof n, "%s/graficos/%08x_%c.bin", rutaDatos.c_str(), (unsigned)k, t == GL_VERTEX_SHADER ? 'v' : 'f'); return n; }
static GLuint guardada(GLenum t, uint32_t k) {
    std::vector<uint8_t> b; uint32_t c[2]; if (!leeArchivo(sitio(k, t), b) || b.size() < 16) return 0;
    memcpy(c, b.data(), 8); if (c[0] != b.size() - 8 || c[1] != crc32(0, &b[8], (uInt)(b.size() - 8))) return 0;
    GLuint h = glCreateShader(t); glShaderBinary(1, &h, 0, &b[8], (GLsizei)(b.size() - 8));
    if (glGetError()) { glDeleteShader(h); return 0; }
    return h;
}
static void guarda(GLuint h, GLenum t, uint32_t k) {
    std::vector<uint8_t> b(256 * 1024); GLsizei n = 0; vglGetShaderBinary(h, (GLsizei)b.size() - 8, &n, &b[8]); if (n <= 0) return;
    const uint32_t c[2] = {(uint32_t)n, (uint32_t)crc32(0, &b[8], (uInt)n)}; memcpy(b.data(), c, 8);
    if (FILE *f = fopen(sitio(k, t).c_str(), "wb")) { fwrite(b.data(), 1, (size_t)n + 8, f); fclose(f); }
}
#endif
static Prog programa(const char *f, unsigned cons, unsigned mue, const char *nom, const char *kVert = ::kVert) {
#ifdef VITA
    vglSetSemanticBindingMode(VGL_MODE_SHADER_PAIR);
#endif
    GLuint v = 0, g = 0;
#ifdef VITA
    const uint32_t clave = (uint32_t)crc32(crc32(1, (const Bytef *)kVert, (uInt)strlen(kVert)), (const Bytef *)f, (uInt)strlen(f));
    v = guardada(GL_VERTEX_SHADER, clave); g = v ? guardada(GL_FRAGMENT_SHADER, clave) : 0;
    if (!g) { v = sombra(GL_VERTEX_SHADER, kVert); g = sombra(GL_FRAGMENT_SHADER, f); guarda(v, GL_VERTEX_SHADER, clave); guarda(g, GL_FRAGMENT_SHADER, clave); }
#else
    v = sombra(GL_VERTEX_SHADER, kVert); g = sombra(GL_FRAGMENT_SHADER, f);
#endif
    Prog p; p.id = glCreateProgram(); glAttachShader(p.id, v); glAttachShader(p.id, g);
    glBindAttribLocation(p.id, 0, "pos"); glBindAttribLocation(p.id, 1, "uv"); glBindAttribLocation(p.id, 2, "col");
    glLinkProgram(p.id); GLint ok = 0; glGetProgramiv(p.id, GL_LINK_STATUS, &ok); if (!ok) anota("ERROR: programa %s sin enlazar", nom);
    glUseProgram(p.id); enUso = p.id;
    p.esc = glGetUniformLocation(p.id, "esc");
    char b[16];
    for (int i = 0; i < 32; i++) { p.c[i] = -1; if (cons >> i & 1) { snprintf(b, sizeof b, "c%d", i); p.c[i] = glGetUniformLocation(p.id, b); } }
    for (int i = 0; i < 8; i++) if (mue >> i & 1) { snprintf(b, sizeof b, "s%d", i); GLint u = glGetUniformLocation(p.id, b); if (u >= 0) glUniform1i(u, i); }
    return p;
}

// ---- imagenes ----
static int hueco() { if (!libres.empty()) { int i = libres.back(); libres.pop_back(); return i; } imgs.emplace_back(); return (int)imgs.size() - 1; }
static void pon(int u, GLuint t) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(GL_TEXTURE_2D, t); }
// Paleta y bloques comprimidos a color completo.
static void deshace(const Imagen &i, const uint8_t *d, std::vector<uint32_t> &o) {
    o.resize((size_t)i.pw * i.ph);
    if (i.tipo == I_RGBA) { memcpy(o.data(), d, o.size() * 4); return; }
    if (i.tipo == I_PALETA) { uint32_t p[256]; memcpy(p, d, 1024); for (size_t k = 0; k < o.size(); k++) o[k] = p[d[1024 + k]]; return; }
    for (int y = 0; y < i.ph; y += 4) for (int x = 0; x < i.pw; x += 4) {
        uint8_t a[16]; memset(a, 255, 16);
        if (i.tipo == I_DXT5) {
            int t[8] = {d[0], d[1]}; for (int k = 1; k < 7; k++) t[k + 1] = t[0] > t[1] ? ((7 - k) * t[0] + k * t[1]) / 7 : k < 5 ? ((5 - k) * t[0] + k * t[1]) / 5 : k == 5 ? 0 : 255;
            uint64_t b = 0; memcpy(&b, d + 2, 6); for (int k = 0; k < 16; k++) a[k] = (uint8_t)t[b >> 3 * k & 7];
            d += 8;
        }
        const int q[2] = {d[0] | d[1] << 8, d[2] | d[3] << 8}; uint32_t k, c[4]; memcpy(&k, d + 4, 4); d += 8; int e[4][3];
        for (int j = 0; j < 2; j++) { const int r = q[j] >> 11, g = q[j] >> 5 & 63, b = q[j] & 31; e[j][0] = r << 3 | r >> 2; e[j][1] = g << 2 | g >> 4; e[j][2] = b << 3 | b >> 2; }
        for (int j = 0; j < 3; j++) { e[2][j] = (2 * e[0][j] + e[1][j]) / 3; e[3][j] = (e[0][j] + 2 * e[1][j]) / 3; }
        for (int j = 0; j < 4; j++) c[j] = (uint32_t)(e[j][0] | e[j][1] << 8 | e[j][2] << 16);
        for (int j = 0; j < 16; j++) o[(size_t)(y + (j >> 2)) * i.pw + x + (j & 3)] = c[k >> 2 * j & 3] | (uint32_t)a[j] << 24;
    }
}
// Que puntos no tienen rojo, sin deshacer la imagen entera (30 ms por fotograma en la Vita).
static void sinRojo(Imagen &i, const uint8_t *d) {
    const size_t n = (size_t)i.pw * i.ph; i.negro.assign((n + 7) / 8, 0); auto pon1 = [&](size_t j) { i.negro[j >> 3] |= 1 << (j & 7); };
    if (i.tipo == I_RGBA) { for (size_t j = 0; j < n; j++) if (!d[j * 4]) pon1(j); return; }
    if (i.tipo == I_PALETA) { for (size_t j = 0; j < n; j++) if (!d[d[1024 + j] * 4]) pon1(j); return; }
    for (int y = 0; y < i.ph; y += 4) for (int x = 0; x < i.pw; x += 4) {
        if (i.tipo == I_DXT5) d += 8;
        const int a = d[1] >> 3, b = d[3] >> 3; uint32_t k; memcpy(&k, d + 4, 4); d += 8;  // rojo de 5 bits: es cero solo si lo son los cinco
        if (a && b) continue;   // los dos extremos con rojo: ningun punto a cero
        const int ra = a << 3 | a >> 2, rb = b << 3 | b >> 2; const bool cero[4] = {!ra, !rb, (2 * ra + rb) / 3 == 0, (ra + 2 * rb) / 3 == 0};
        for (int j = 0; j < 16; j++) if (cero[k >> 2 * j & 3]) pon1((size_t)(y + (j >> 2)) * i.pw + x + (j & 3));
    }
}
static double pesa(const Imagen &i) { return (double)i.pw * i.ph * (i.tipo == I_RGBA ? 4 : i.tipo == I_DXT1 ? .5 : 1) + (i.tipo == I_PALETA ? 1024 : 0); }
static void crea(Imagen &i, const uint8_t *d) {
    glGenTextures(1, &i.id); pon(7, i.id); i.m = -1; if (!i.iw) { i.iw = 1.f / i.w; i.ih = 1.f / i.h; }
#ifdef VITA
    if (i.tipo == I_PALETA) glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_PALETTE8_RGBA8_OES, i.pw, i.ph, 0, 1024 + i.pw * i.ph, d);
    else if (i.tipo != I_RGBA) glCompressedTexImage2D(GL_TEXTURE_2D, 0, i.tipo == I_DXT1 ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, i.pw, i.ph, 0, (GLsizei)pesa(i), d);
    else
#else
    std::vector<uint32_t> x; if (i.tipo != I_RGBA) { deshace(i, d, x); d = (const uint8_t *)x.data(); }   // en PC no importa la memoria: se deshace y asi se ve lo mismo
#endif
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, i.pw, i.ph, 0, GL_RGBA, GL_UNSIGNED_BYTE, d);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (GLenum e = glGetError()) anota("ERROR [VMEM-bound]: imagen de %dx%d tipo %d sin crear (%x) %s", i.pw, i.ph, i.tipo, e, i.ruta.c_str());
    bytes += pesa(i); pintaCuenta.subidas++;
}
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint32_t siete(const std::vector<uint8_t> &b, size_t &p) { uint32_t v = 0; int k = 0; while (p < b.size()) { uint8_t x = b[p++]; v |= (uint32_t)(x & 127) << k; k += 7; if (x < 128) break; } return v; }
// Cabecera de un .xnb: deja p delante del primer objeto.
static bool xnb(const std::string &r, std::vector<uint8_t> &b, size_t &p) {
    if (!leeDatos(r + ".xnb", b) || b.size() < 12 || memcmp(b.data(), "XNB", 3) || b[5] & 0x80) { anota("AVISO: falta %s", r.c_str()); return false; }
    p = 10; int n = (int)siete(b, p);
    while (n-- > 0 && p < b.size()) { uint32_t l = siete(b, p); p += l + 4; }
    siete(b, p); siete(b, p);
    return p < b.size();
}
// Pixeles de una imagen. Las normales van a color completo; las de letras, comprimidas (DXT3), y se deshacen aqui.
static const uint8_t *lamina(const std::vector<uint8_t> &b, size_t &p, int &w, int &h) {
    if (p + 20 > b.size()) return nullptr;
    const uint32_t f = u32(&b[p]); w = (int)u32(&b[p + 4]); h = (int)u32(&b[p + 8]); const size_t n = u32(&b[p + 16]); p += 20;
    if (p + n > b.size() || w <= 0 || h <= 0) return nullptr;
    const uint8_t *d = &b[p]; p += n;
    if (f == 0) return n == (size_t)w * h * 4 ? d : nullptr;
    if (f != 5 || n != (size_t)((w + 3) / 4) * ((h + 3) / 4) * 16) { anota("ERROR: imagen de tipo %u sin lector", (unsigned)f); return nullptr; }
    static std::vector<uint8_t> o; o.assign((size_t)w * h * 4, 0);
    for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4, d += 16) {
        int c[4][3]; const int q[2] = {d[8] | d[9] << 8, d[10] | d[11] << 8}; const uint32_t k = u32(d + 12);
        for (int i = 0; i < 2; i++) { const int r = q[i] >> 11, g = q[i] >> 5 & 63, a = q[i] & 31; c[i][0] = r << 3 | r >> 2; c[i][1] = g << 2 | g >> 4; c[i][2] = a << 3 | a >> 2; }
        for (int i = 0; i < 3; i++) { c[2][i] = (2 * c[0][i] + c[1][i]) / 3; c[3][i] = (c[0][i] + 2 * c[1][i]) / 3; }
        for (int j = 0; j < 16; j++) {
            const int px = x + (j & 3), py = y + (j >> 2); if (px >= w || py >= h) continue;
            uint8_t *t = &o[((size_t)py * w + px) * 4]; for (int i = 0; i < 3; i++) t[i] = (uint8_t)c[k >> 2 * j & 3][i];
            t[3] = (uint8_t)((d[j >> 1] >> (j & 1 ? 4 : 0) & 15) * 17);
        }
    }
    return o.data();
}
static std::unordered_map<std::string, int> cargadas;
bool texNegro(int t, int n) {
    const Imagen &i = imgs[t]; const int x = n % i.w, y = n / i.w;
    if (i.negro.empty()) { uint32_t p; texLee(t, x, y, 1, 1, &p); return !(p & 255); }
    const int a = std::min(i.pw - 1, (int)((x + .5f) * i.iw * i.pw)), b = std::min(i.ph - 1, (int)((y + .5f) * i.ih * i.ph)); const size_t j = (size_t)b * i.pw + a;
    return i.negro[j >> 3] >> (j & 7) & 1;
}
CargaImagenes cargaImagenes;
int texCarga(const std::string &r) {
    std::vector<uint8_t> b; size_t p; int w, h; const uint8_t *d;
    if (paqueteHay()) {
        // La misma imagen pedida por dos sitios (los dos mundos de un nivel) se guarda una vez.
        auto ya = cargadas.find(r); if (ya != cargadas.end()) { imgs[ya->second].veces++; return ya->second; }
        const int32_t m0 = plataformaMicros(); CabImagen c; if (!leeDatos(r + ".xnb", b) || b.size() < sizeof c) { anota("AVISO: falta %s", r.c_str()); return 0; }
        const int32_t m1 = plataformaMicros(); memcpy(&c, b.data(), sizeof c); if (c.magia != kMagiaImagen || sizeof c + c.n > b.size()) { anota("AVISO: imagen rota: %s", r.c_str()); return 0; }
        int k = hueco(); Imagen &i = imgs[k]; i = Imagen(); i.w = c.w; i.h = c.h; i.pw = c.pw; i.ph = c.ph; i.tipo = c.tipo; i.viva = true; i.ruta = r;
        i.iw = (float)c.a / ((float)c.w * c.pw); i.ih = (float)c.b / ((float)c.h * c.ph); crea(i, b.data() + sizeof c); cargadas[r] = k;
        if (strncasecmp(r.c_str(), "Content/videos/", 15) == 0) {
            sinRojo(i, b.data() + sizeof c);
        }
        cargaImagenes.n++; cargaImagenes.lee += m1 - m0; cargaImagenes.crea += plataformaMicros() - m1;
        return k;
    }
    if (!xnb(r, b, p) || !(d = lamina(b, p, w, h))) return 0;
    int k = hueco(); Imagen &i = imgs[k]; i = Imagen(); i.w = i.pw = w; i.h = i.ph = h; i.viva = true; i.ruta = r; crea(i, d);
    return k;
}
int texNueva(int w, int h, bool lz, bool conserva) {
    int k = hueco(); Imagen &i = imgs[k]; i = Imagen(); i.w = w; i.h = h; i.viva = true; i.lienzo = lz; i.conserva = conserva;
    i.pw = std::max(1, (int)std::lround(w * escala)); i.ph = std::max(1, (int)std::lround(h * escala));
    if (lz) i.pw = (i.pw + 7) & ~7;  // la grafica de la Vita guarda las filas de 8 en 8 pixeles: asi no sobra nada
    if (w == virA && h == virB && lz) { i.pw = panA; i.ph = panB; }
    return k;  // la memoria no se pide hasta que se usa: el juego crea muchas que no llega a tocar
}
static void hazla(Imagen &i) { if (!i.id && i.pw > 0) crea(i, std::vector<uint8_t>((size_t)i.pw * i.ph * 4).data()); }
void texSuelta(int t) {
    if (t <= 0 || !imgs[t].viva) return;
    Imagen &i = imgs[t]; if (--i.veces > 0) return;
    if (!i.ruta.empty()) { auto ya = cargadas.find(i.ruta); if (ya != cargadas.end() && ya->second == t) cargadas.erase(ya); }
    if (i.marco) marcosLibres.push_back(i.marco);
    if (i.id) { glDeleteTextures(1, &i.id); bytes -= pesa(i); }
    for (int &u : uniTex) if (u == t) u = 0;
    if (actual == t) actual = 0;
    i = Imagen(); libres.push_back(t);
}
int texMide(int t, bool alto) { return alto ? imgs[t].h : imgs[t].w; }
// Cada lienzo tiene su marco. La Vita no admite mas de unos 47 y borrarlos no los devuelve: se reutilizan.
static void aMarco(Imagen &i) {
    hazla(i);
    if (!i.marco) {
        if (!marcosLibres.empty()) { i.marco = marcosLibres.back(); marcosLibres.pop_back(); }
        else { glGenFramebuffers(1, &i.marco); if (++marcos == 40) anota("AVISO: ya hay 40 marcos"); }
        glBindFramebuffer(GL_FRAMEBUFFER, i.marco); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, i.id, 0);
        GLenum e = glCheckFramebufferStatus(GL_FRAMEBUFFER); if (e != GL_FRAMEBUFFER_COMPLETE) anota("ERROR: lienzo de %dx%d sin preparar (%x)", i.pw, i.ph, e);
    } else glBindFramebuffer(GL_FRAMEBUFFER, i.marco);
}
static void aPantalla() {
#ifdef VITA
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
#else
    glBindFramebuffer(GL_FRAMEBUFFER, marcoPan);
#endif
    glViewport(0, 0, panA, panB);
}
static void borra(uint32_t c) { glClearColor((c & 255) / 255.f, (c >> 8 & 255) / 255.f, (c >> 16 & 255) / 255.f, (c >> 24) / 255.f); glClear(GL_COLOR_BUFFER_BIT); }
static void vuelve() { atado = false; }
static void prepara() {
    if (!atado) { if (actual) { aMarco(imgs[actual]); glViewport(0, 0, imgs[actual].pw, imgs[actual].ph); } else aPantalla(); atado = true; }
    bool &l = actual ? imgs[actual].limpiar : panLimpiar; if (l) { l = false; borra(actual ? imgs[actual].color : panColor); }
}
static void alDia(Imagen &i) { if (!i.limpiar) return; i.limpiar = false; aMarco(i); glViewport(0, 0, i.pw, i.ph); borra(i.color); atado = false; }  // se va a leer un lienzo borrado y sin pintar
// Lee y escribe con las medidas del juego aunque la imagen se guarde a la escala de la pantalla. Ida y vuelta deja lo mismo.
void texLee(int t, int x, int y, int w, int h, uint32_t *d) {
    if (t && !imgs[t].ruta.empty()) {
        if (paqueteHay()) {  // el juego mira los pixeles de las animaciones a cada cuadro: se recuerda la ultima
            static std::string cual; static std::vector<uint32_t> px; const Imagen &i = imgs[t];
            if (cual != i.ruta) { std::vector<uint8_t> b; if (!leeDatos(i.ruta + ".xnb", b) || b.size() < sizeof(CabImagen)) return; deshace(i, b.data() + sizeof(CabImagen), px); cual = i.ruta; }
            const float kx = i.iw * i.pw, ky = i.ih * i.ph;
            for (int j = 0; j < h; j++) for (int q = 0; q < w; q++) d[(size_t)j * w + q] = px[(size_t)std::min(i.ph - 1, (int)((y + j + .5f) * ky)) * i.pw + std::min(i.pw - 1, (int)((x + q + .5f) * kx))];
            return;
        }
        std::vector<uint8_t> b; size_t p; int a, c; const uint8_t *s;
        if (!xnb(imgs[t].ruta, b, p) || !(s = lamina(b, p, a, c))) return;
        for (int j = 0; j < h; j++) memcpy(d + (size_t)j * w, s + ((size_t)(y + j) * a + x) * 4, w * 4);
        return;
    }
    const int pw = t ? imgs[t].pw : panA, ph = t ? imgs[t].ph : panB;
    const float kx = t ? (float)pw / imgs[t].w : (float)panA / virA, ky = t ? (float)ph / imgs[t].h : (float)panB / virB;
    const int x0 = (int)((x + .5f) * kx), x1 = std::min(pw - 1, (int)((x + w - .5f) * kx)), y0 = (int)((y + .5f) * ky), y1 = std::min(ph - 1, (int)((y + h - .5f) * ky)), a = x1 - x0 + 1;
    std::vector<uint32_t> b((size_t)a * (y1 - y0 + 1));
    if (t) { alDia(imgs[t]); aMarco(imgs[t]); } else { if (panLimpiar) { panLimpiar = false; aPantalla(); borra(panColor); } aPantalla(); } glFinish();
    glReadPixels(x0, t ? y0 : ph - 1 - y1, a, y1 - y0 + 1, GL_RGBA, GL_UNSIGNED_BYTE, b.data()); vuelve();
    for (int j = 0; j < h; j++) {
        int q = std::min(y1, (int)((y + j + .5f) * ky)); q = t ? q - y0 : y1 - q;
        for (int i = 0; i < w; i++) d[(size_t)j * w + i] = b[(size_t)q * a + std::min(x1, (int)((x + i + .5f) * kx)) - x0];
    }
}
void texPon(int t, int x, int y, int w, int h, const uint32_t *d) {
    Imagen &i = imgs[t]; const float kx = (float)i.w / i.pw, ky = (float)i.h / i.ph;
    const int x0 = std::max(0, (int)std::ceil(x / kx - .5f)), x1 = std::min(i.pw, (int)std::ceil((x + w) / kx - .5f)), y0 = std::max(0, (int)std::ceil(y / ky - .5f)), y1 = std::min(i.ph, (int)std::ceil((y + h) / ky - .5f));
    if (x1 <= x0 || y1 <= y0) return;
    std::vector<uint32_t> b((size_t)(x1 - x0) * (y1 - y0));
    for (int q = y0; q < y1; q++) for (int p = x0; p < x1; p++) b[(size_t)(q - y0) * (x1 - x0) + p - x0] = d[(size_t)std::clamp((int)((q + .5f) * ky) - y, 0, h - 1) * w + std::clamp((int)((p + .5f) * kx) - x, 0, w - 1)];
    alDia(i); hazla(i); glFinish(); pon(7, i.id); glTexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, x1 - x0, y1 - y0, GL_RGBA, GL_UNSIGNED_BYTE, b.data()); pintaCuenta.subidas++;
}

// ---- lienzos ----
static std::string vuelca; static int volcados;   // pruebas: guarda en PNG cada lienzo segun se termina
void pintaVuelca(const std::string &dir) { vuelca = dir; volcados = 0; }
static void vuelcaUno() {
    prepara();
    const int w = actual ? imgs[actual].pw : panA, h = actual ? imgs[actual].ph : panB; std::vector<uint8_t> b((size_t)w * h * 4);
    glFinish(); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, b.data()); char n[40]; snprintf(n, sizeof n, "/l%02d_%d_%dx%d.png", volcados++, actual, w, h);
    double m = 0, a = 0; for (size_t i = 0; i < b.size(); i++) (i % 4 == 3 ? a : m) += b[i];
    anota("lienzo %s: color medio %.1f, opacidad %.1f", n, m / (w * h * 3), a / (w * h)); guardaPng((vuelca + n).c_str(), b.data(), w, h);
}
// Pruebas: cuanto tarda la grafica en cada lienzo del cuadro (glFinish al cambiar) y que se pinta en el.
struct Tramo { double ms = 0; int veces = 0; std::string que; }; static std::vector<Tramo> tramos; static int tramo, midiendo, medidos; static double (*reloj)() = nullptr, tAntes; static std::map<std::string, std::pair<int, double>> cosas;
int pruebaVariante = -1, pruebaVariantes;  // pruebas: con "variantes", cada medida quita una pieza distinta
void pintaMide(int cuadros, double (*ms)()) {
    if (pruebaVariantes) { pruebaVariante++; anota("variante %d", pruebaVariante); }
    double lz = 0; for (auto &i : imgs) if (i.viva && i.id && i.lienzo) lz += pesa(i);
    anota("lienzos: %.1f MiB de %.1f", lz / 1048576, bytes / 1048576);
    for (auto &i : imgs) if (i.viva && i.id && (i.lienzo || pesa(i) > 1e6)) anota("  %s%dx%d tipo %d de %dx%d %s", i.lienzo ? "lienzo " : "", i.pw, i.ph, i.tipo, i.w, i.h, i.ruta.c_str());
    midiendo = cuadros; medidos = 0; reloj = ms; tramos.clear(); }
static void tramoFin() {
    if (!midiendo || !reloj) return;
    prepara(); glFinish(); const double h = reloj(); if ((int)tramos.size() <= tramo) tramos.resize(tramo + 1); Tramo &x = tramos[tramo++]; x.ms += h - tAntes; x.veces++; tAntes = h;
    if (x.que.empty() || medidos + 1 == midiendo) { char b[120]; snprintf(b, sizeof b, "%s %dx%d:", actual ? "lienzo" : "pantalla", actual ? imgs[actual].pw : panA, actual ? imgs[actual].ph : panB); x.que = b; for (auto &c : cosas) { snprintf(b, sizeof b, " %s x%d %.0f%%;", c.first.c_str(), c.second.first, c.second.second * 100); x.que += b; } }
    cosas.clear();
}
void lienzo(int t) {
    if (t == actual && t == 0) return;
    if (!cosas.empty()) tramoFin();
    if (!vuelca.empty()) vuelcaUno();
    actual = t; vuelve(); pintaCuenta.lienzos++;
    if (t && !imgs[t].conserva) { imgs[t].limpiar = true; imgs[t].color = 0; }
}
void limpiaLienzo(uint32_t c) {
    if (!actual) { panLimpiar = true; panColor = c; return; }
    Imagen &i = imgs[actual]; i.limpiar = true; i.color = c;
    if (i.basto && !i.mitad) {  // solo guarda luces suaves: con la mitad de puntos por lado basta
        i.mitad = true; if (i.marco) marcosLibres.push_back(i.marco);
        if (i.id) { glDeleteTextures(1, &i.id); bytes -= pesa(i); }
        for (int &m : uniTex) if (m == actual) m = 0;
        i.marco = i.id = 0; i.pw = (i.pw / 2 + 7) & ~7; i.ph /= 2; atado = false;
    }
    // El lienzo que nace gris es el mapa de la curvatura y las ondas: cambia despacio y con la mitad de puntos basta.
    if (c == 0xff808080u && !i.id && atajoEfecto) { i.pw = (i.pw / 2 + 7) & ~7; i.ph /= 2; }
}
void pantallaMide(int w, int h) { virA = w; virB = h; anota("el juego cree tener una pantalla de %dx%d", w, h); }
void unidad(int i, int t) { if (i >= 0 && i < 8) uniTex[i] = t; }
void muestreo(int i, int m) { if (i >= 0 && i < 8) uniMue[i] = m; }
static void ata(int u, int t, int m) {
    if (!t) { pon(u, 0); return; }
    Imagen &i = imgs[t]; if (i.limpiar && t != actual) alDia(i); hazla(i); pon(u, i.id);
    if (i.m == m) return;
    i.m = m; const int f = m & 1 ? GL_LINEAR : GL_NEAREST, r = m & 2 ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, r); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, r);
}

// ---- tandas ----
bool (*atajoEfecto)(const char *, const float *const *, std::vector<Vert> &, Atajo &); static std::map<const char *, Prog> rapidos;
struct Tanda { int tex, n; };
struct Lote { std::vector<Vert> v; std::vector<Tanda> t; bool vivo = false; };
static std::vector<Lote> lotes(1);
static std::vector<uint16_t> indices;
static const int kMax = 4096;
int loteNuevo() { for (size_t i = 1; i < lotes.size(); i++) if (!lotes[i].vivo) { lotes[i].vivo = true; return (int)i; } lotes.emplace_back(); lotes.back().vivo = true; return (int)lotes.size() - 1; }
void loteSuelta(int l) { lotes[l] = Lote(); }
void loteEmpieza(int l) { lotes[l].v.clear(); lotes[l].t.clear(); }
void loteCuadro(int l, int t, float x, float y, float w, float h, float sx, float sy, float sw, float sh, uint32_t c, float giro, float ox, float oy, int fx) {
    Lote &o = lotes[l]; const Imagen &i = imgs[t];
    if (!i.viva) return;
    if (o.t.empty() || o.t.back().tex != t) o.t.push_back({t, 0});
    o.t.back().n++;
    const float iw = i.iw ? i.iw : 1.f / i.w, ih = i.ih ? i.ih : 1.f / i.h; float u0 = sx, u1 = sx + sw, v0 = sy, v1 = sy + sh;
    if (escala != 1 && !i.lienzo) {  // al encoger, un trozo de una imagen no debe coger pixeles de su vecino
        if (sw > 2 && (sx > 0 || u1 < i.w)) { u0 += .5f; u1 -= .5f; }
        if (sh > 2 && (sy > 0 || v1 < i.h)) { v0 += .5f; v1 -= .5f; }
    }
    u0 *= iw; u1 *= iw; v0 *= ih; v1 *= ih;
    if (fx & 1) std::swap(u0, u1);
    if (fx & 2) std::swap(v0, v1);
    const float a0 = -ox * w, a1 = a0 + w, b0 = -oy * h, b1 = b0 + h;
    size_t n = o.v.size(); o.v.resize(n + 4); Vert *q = &o.v[n];
    if (giro != 0) {
        const float co = std::cos(giro), se = std::sin(giro);
        q[0] = {x + a0 * co - b0 * se, y + a0 * se + b0 * co, u0, v0, c}; q[1] = {x + a1 * co - b0 * se, y + a1 * se + b0 * co, u1, v0, c};
        q[2] = {x + a1 * co - b1 * se, y + a1 * se + b1 * co, u1, v1, c}; q[3] = {x + a0 * co - b1 * se, y + a0 * se + b1 * co, u0, v1, c};
    } else { q[0] = {x + a0, y + b0, u0, v0, c}; q[1] = {x + a1, y + b0, u1, v0, c}; q[2] = {x + a1, y + b1, u1, v1, c}; q[3] = {x + a0, y + b1, u0, v1, c}; }
}
static GLenum factor(int f) {
    static const GLenum k[13] = {GL_ONE, GL_ZERO, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_ONE, GL_ZERO, GL_SRC_ALPHA_SATURATE};
    return k[f < 13 ? f : 0];
}
static GLenum cuenta(int f) { static const GLenum k[5] = {GL_FUNC_ADD, GL_FUNC_SUBTRACT, GL_FUNC_REVERSE_SUBTRACT, GL_MIN, GL_MAX}; return k[f < 5 ? f : 0]; }
void loteAcaba(int l, int mz, int muestra, int plantilla, int, int efecto) {
    Lote &o = lotes[l];
    if (plantilla) { static bool dicho = false; if (!dicho) { dicho = true; anota("PENDIENTE: dibujo con plantilla (pantalla partida)"); } }
    if (o.v.empty()) return;
    const Efecto *e = efecto > 0 && efecto < (int)efectos.size() && efectos[efecto].vivo ? &efectos[efecto] : nullptr;
    Atajo at; const bool corto = e && atajoEfecto && o.t.size() == 1 && atajoEfecto(e->d->nombre, e->p.data(), o.v, at); if (corto) o.t[0].n = (int)o.v.size() / 4;
    if (corto) for (int i = 1; i < 8; i++) if (at.bastos >> i & 1 && uniTex[i] && imgs[uniTex[i]].lienzo) imgs[uniTex[i]].basto = true;
    if (corto && !rapidos.count(at.frag)) { rapidos[at.frag] = programa(at.frag, at.cons, at.muestras, e->d->nombre, at.vert); enUso = 0; }
    Prog &p = corto ? rapidos[at.frag] : e ? progs[e->d] : liso; const unsigned muestras = corto ? at.muestras : e ? e->d->muestras : 1;
    if (enUso != p.id) { glUseProgram(p.id); enUso = p.id; }
    const float A = actual ? (float)imgs[actual].w : (float)virA, B = actual ? (float)imgs[actual].h : (float)virB;
    const float esc[4] = {2 / A, actual ? 2 / B : -2 / B, -1, actual ? -1.f : 1.f};  // los lienzos se guardan con la fila 0 abajo: asi se leen igual que una imagen
    if (memcmp(esc, p.puesta, sizeof esc)) { glUniform4fv(p.esc, 1, esc); memcpy(p.puesta, esc, sizeof esc); }
    if (e) {
        pintaCuenta.efectos++;
        static double c[32][4];
        if (corto) { for (int i = 0; i < 4; i++) if (p.c[i] >= 0) glUniform4fv(p.c[i], 1, at.c[i]); }
        else { memset(c, 0, sizeof c); e->d->calcula(e->p.data(), c); }
        if (!corto) for (int i = 0; i < 32; i++) if (p.c[i] >= 0) { const float f[4] = {(float)c[i][0], (float)c[i][1], (float)c[i][2], (float)c[i][3]}; glUniform4fv(p.c[i], 1, f); }
        for (int i = 1; i < 8; i++) if (muestras >> i & 1) {
            int m = uniMue[i]; for (int j = 1; j < 8; j++) if (muestras >> j & 1 && uniTex[j] == uniTex[i]) m |= uniMue[j] & 2;
            ata(i, uniTex[i], m);
        }
    }
    const int sc = mz & 15, dc = mz >> 4 & 15, fc = mz >> 8 & 15, sa = mz >> 12 & 15, da = mz >> 16 & 15, fa = mz >> 20 & 15;
    if (sc == 0 && dc == 1 && sa == 0 && da == 1 && !fc && !fa) glDisable(GL_BLEND);
    else { glEnable(GL_BLEND); glBlendFuncSeparate(factor(sc), factor(dc), factor(sa), factor(da)); glBlendEquationSeparate(cuenta(fc), cuenta(fa)); }
    if (midiendo) {
        double s = 0; for (size_t i = 0; i + 3 < o.v.size(); i += 4) { const Vert *q = &o.v[i]; float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f; for (int k = 0; k < 4; k++) { a0 = std::min(a0, q[k].x); a1 = std::max(a1, q[k].x); b0 = std::min(b0, q[k].y); b1 = std::max(b1, q[k].y); } s += std::max(0.f, std::min(a1, A) - std::max(a0, 0.f)) * std::max(0.f, std::min(b1, B) - std::max(b0, 0.f)) / (A * B); }
        char b[60]; snprintf(b, sizeof b, "%s/%06x", e ? e->d->nombre : "liso", mz & 0xffffff); auto &c = cosas[b]; c.first += (int)o.t.size(); c.second += s;
    }
    const Vert *v = o.v.data();
    for (const Tanda &t : o.t) {
        // El modo va con la imagen: si la misma esta tambien en otra unidad que la repite (la nieve al cambiar de nivel), se repite en las dos.
        int m0 = muestra; if (e) for (int i = 1; i < 8; i++) if (e->d->muestras >> i & 1 && uniTex[i] == t.tex) m0 |= uniMue[i] & 2;
        ata(0, t.tex, m0);
        if (!e) {   // los dibujos grandes sin tinte van con un programa que cuesta menos de la mitad por punto
            bool blanco = true; float s = 0; for (int i = 0; blanco && i < t.n * 4; i += 4) { const Vert *q = v + i; blanco = (q[0].c & q[1].c & q[2].c & q[3].c) == 0xffffffffu; s += std::fabs((q[2].x - q[0].x) * (q[2].y - q[0].y)); }
            Prog &z = blanco && s > A * B * .04f ? llano : liso;
            if (enUso != z.id) { glUseProgram(z.id); enUso = z.id; if (memcmp(esc, z.puesta, sizeof esc)) { glUniform4fv(z.esc, 1, esc); memcpy(z.puesta, esc, sizeof esc); } }
        }
        for (int n = t.n; n > 0;) {
            const int k = std::min(n, kMax);
            prepara();
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), &v->x); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), &v->u); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vert), &v->c);
            glDrawElements(GL_TRIANGLES, k * 6, GL_UNSIGNED_SHORT, indices.data());
            v += k * 4; n -= k; pintaCuenta.tandas++; pintaCuenta.cuadros += k;
        }
    }
    o.v.clear(); o.t.clear();
}

// ---- efectos ----
int efectoNuevo(const std::string &n) {
    const EfectoDef *d = efectosJuego; while (d->nombre && strcasecmp(d->nombre, n.c_str())) d++;
    if (!d->nombre) { anota("ERROR: no se conoce el efecto %s", n.c_str()); return 0; }
    if (!progs.count(d)) progs[d] = programa(d->texto, d->cons, d->muestras, d->nombre);
    Efecto e{d, {}, {}, true};
    for (int i = 0; i < d->npars; i++) e.v.emplace_back(d->pars[i].inicial, d->pars[i].inicial + d->pars[i].n);
    for (auto &x : e.v) e.p.push_back(x.data());
    efectos.push_back(std::move(e));   // al mover, los numeros siguen en su sitio
    return (int)efectos.size() - 1;
}
void efectoSuelta(int e) { efectos[e].vivo = false; }
int efectoParam(int e, const std::string &n) {
    if (!e) return -1;
    const EfectoDef *d = efectos[e].d; for (int i = 0; i < d->npars; i++) if (n == d->pars[i].nombre) return i;
    anota("AVISO: el efecto %s no tiene %s", d->nombre, n.c_str()); return -1;
}
void efectoPon(int e, int p, int i, const float *v, int n) { auto &x = efectos[e].v[p]; for (int k = 0; k < n && i + k < (int)x.size(); k++) x[i + k] = v[k]; }

// ---- letras ----
struct Signo { float x, y, w, h, cx, cy, ch, a, b, c; };
struct Letra { int tex, alto; float hueco; std::map<uint16_t, int> cual; std::vector<Signo> s; int otro = -1;
    int suya = 0, aw = 0; std::vector<Signo> suyos; std::vector<uint8_t> px; };  // la original, para volver a ella y para las letras que falten
static std::vector<Letra> letras(1);
// Letra de otro archivo (menu MODS): se dibuja cada signo de nuevo en otra lamina. Las medidas (a, b, c, alto) no cambian,
// asi ningun texto se mueve; solo cambia el dibujo.
static std::vector<uint8_t> fuenteTtf;
static Dibujante *dib;
struct Ttf : Dibujante {
    stbtt_fontinfo f;
    bool abre() { return !fuenteTtf.empty() && stbtt_InitFont(&f, fuenteTtf.data(), stbtt_GetFontOffsetForIndex(fuenteTtf.data(), 0)); }
    bool caja(uint16_t c, float b[4]) override {
        const int g = stbtt_FindGlyphIndex(&f, c); int x0, y0, x1, y1; if (!g || !stbtt_GetGlyphBox(&f, g, &x0, &y0, &x1, &y1)) return false;
        b[0] = (float)x0; b[1] = (float)y0; b[2] = (float)x1; b[3] = (float)y1; return true;
    }
    bool dibuja(uint16_t c, float ex, float ey, std::vector<uint8_t> &a, int &w, int &h) override {
        const int g = stbtt_FindGlyphIndex(&f, c); int x0, y0, x1, y1; stbtt_GetGlyphBitmapBox(&f, g, ex, ey, &x0, &y0, &x1, &y1);
        w = x1 - x0; h = y1 - y0; if (w <= 0 || h <= 0) return false;
        a.assign((size_t)w * h, 0); stbtt_MakeGlyphBitmap(&f, a.data(), w, h, w, ex, ey, g); return true;
    }
};
static Ttf ttf;
static void viste(Letra &l) {
    if (l.tex != l.suya) texSuelta(l.tex);
    l.tex = l.suya; l.s = l.suyos;
    float H4[4], n4[4];
    auto orig = [&](char c) -> const Signo * { auto q = l.cual.find((uint16_t)c); return q == l.cual.end() ? nullptr : &l.suyos[q->second]; };
    const Signo *H = orig('H'), *N = orig('n'); if (!H) H = orig('0');
    if (!dib || !H || H->h <= 0 || !dib->caja('H', H4) || H4[3] <= 0) return;
    const float ey = H->h / H4[3], base = H->cy + H->h; float ex = ey;   // alto de las mayusculas, el original
    if (N && N->w > 0 && dib->caja('n', n4) && n4[2] > n4[0]) ex = std::min(ex, N->w / (n4[2] - n4[0]));   // y las anchas, sin salirse
    constexpr int k = 3, W = 384;   // tres puntos por cada uno del original; W: ancho de la lamina en puntos originales
    struct Hueco { int car, glifo, x, y, w, h; float ex; };   // glifo: el codigo del signo, o 0 si se copia el original
    std::vector<Hueco> v; int x = 0, y = 0, fila = 0;
    for (auto &c : l.cual) {
        const Signo &o = l.suyos[c.second]; if (o.w <= 0 || o.h <= 0) continue;
        Signo n = o; float gex = ex, bb[4] = {};
        const bool hay = dib->caja(c.first, bb) && bb[2] > bb[0] && bb[3] > bb[1]; const float bx0 = bb[0], by0 = bb[1], bx1 = bb[2], by1 = bb[3];
        if (hay) {
            const float paso = std::max(o.b + o.a + o.c, o.w); if ((bx1 - bx0) * gex > paso) gex = paso / (bx1 - bx0);
            n.w = (bx1 - bx0) * gex; n.h = (by1 - by0) * ey; n.cx = o.cx + (o.w - n.w) / 2; n.cy = base - by1 * ey;
        }
        const int w = (int)std::ceil(n.w) + 2, h = (int)std::ceil(n.h) + 2;
        if (x + w > W) { x = 0; y += fila; fila = 0; }
        v.push_back({c.second, hay ? c.first : 0, x, y, w, h, gex}); n.x = (float)x + 1; n.y = (float)y + 1; l.s[c.second] = n; x += w; fila = std::max(fila, h);
    }
    const int alto = y + fila; if (alto <= 0 || alto > 1360) { l.s = l.suyos; return; }
    std::vector<uint8_t> d((size_t)W * k * alto * k * 4), a;
    for (const Hueco &q : v) {
        const Signo &o = l.suyos[q.car];
        if (q.glifo) {
            int aw, ah; if (!dib->dibuja((uint16_t)q.glifo, q.ex * k, ey * k, a, aw, ah)) continue;
            const int w = std::min(aw, (q.w - 1) * k), h = std::min(ah, (q.h - 1) * k);
            for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) memset(&d[(((size_t)(q.y + 1) * k + j) * W * k + (q.x + 1) * k + i) * 4], a[(size_t)j * aw + i], 4);
        } else   // el signo no esta en esta letra: se copia el original
            for (int j = 0; j < (int)o.h * k; j++) for (int i = 0; i < (int)o.w * k; i++) memcpy(&d[(((size_t)(q.y + 1) * k + j) * W * k + (q.x + 1) * k + i) * 4], &l.px[(((size_t)o.y + j / k) * l.aw + (size_t)o.x + i / k) * 4], 4);
    }
    const int t = hueco(); Imagen &i = imgs[t]; i = Imagen(); i.w = W; i.h = alto; i.pw = W * k; i.ph = alto * k; i.viva = true; crea(i, d.data()); l.tex = t;
}
void pintaFuente(Dibujante *d) { dib = d; for (size_t i = 1; i < letras.size(); i++) if (!letras[i].suyos.empty()) viste(letras[i]); }
void pintaFuente(const std::vector<uint8_t> &b) { fuenteTtf = b; pintaFuente(ttf.abre() ? &ttf : nullptr); }
int letraCarga(const std::string &r) {
    std::vector<uint8_t> b; size_t p; int w, h; const uint8_t *d;
    if (!xnb(r, b, p)) return 0;
    siete(b, p); if (!(d = lamina(b, p, w, h))) { anota("ERROR: letra %s", r.c_str()); return 0; }
    Letra l; l.tex = hueco(); Imagen &i = imgs[l.tex]; i = Imagen(); i.w = i.pw = w; i.h = i.ph = h; i.viva = true; i.ruta = r; crea(i, d);
    auto e32 = [&] { int32_t v = 0; if (p + 4 <= b.size()) memcpy(&v, &b[p], 4); p += 4; return v; };
    auto f32 = [&] { float v = 0; if (p + 4 <= b.size()) memcpy(&v, &b[p], 4); p += 4; return v; };
    auto u8 = [&] { return p < b.size() ? b[p++] : (uint8_t)0; };
    auto car = [&] { uint32_t c = u8(); int m = c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0; if (m) c &= 0x3f >> m; while (m--) c = c << 6 | (u8() & 63); return (uint16_t)c; };
    siete(b, p); const int n = e32(); if (n < 0 || n > 65536) return 0;
    l.s.resize(n);
    for (Signo &s : l.s) { s.x = (float)e32(); s.y = (float)e32(); s.w = (float)e32(); s.h = (float)e32(); }
    siete(b, p); e32(); for (Signo &s : l.s) { s.cx = (float)e32(); s.cy = (float)e32(); e32(); s.ch = (float)e32(); }
    siete(b, p); e32(); for (int k = 0; k < n; k++) l.cual[car()] = k;
    l.alto = e32(); l.hueco = f32();
    siete(b, p); e32(); for (Signo &s : l.s) { s.a = f32(); s.b = f32(); s.c = f32(); }
    if (u8()) { auto q = l.cual.find(car()); if (q != l.cual.end()) l.otro = q->second; }
    l.suya = l.tex;
    if (r.find("ingdings") == std::string::npos) {   // los dibujitos no se cambian
        std::vector<uint8_t> c; size_t q; int cw, ch; const uint8_t *s0;
        if (xnb(r, c, q)) { siete(c, q); if ((s0 = lamina(c, q, cw, ch))) { l.px.assign(s0, s0 + (size_t)cw * ch * 4); l.aw = cw; l.suyos = l.s; viste(l); } }
    }
    letras.push_back(std::move(l)); return (int)letras.size() - 1;
}
int letraAlto(int f) { return letras[f].alto; }
static const Signo *signo(const Letra &l, uint16_t c) {
    auto q = l.cual.find(c); int k = q == l.cual.end() ? l.otro : q->second;
    if (k < 0) { static int avisos = 0; if (avisos++ < 10) anota("AVISO: letra sin dibujo: U+%04X", c); q = l.cual.find('?'); if (q == l.cual.end()) return nullptr; k = q->second; }
    return &l.s[k];
}
void letraMide(int f, const uint16_t *s, int n, int alto, float *m) {
    const Letra &l = letras[f]; m[0] = m[1] = 0; if (!n) return;
    float x = 0, fin = 0, ancho = 0, al = (float)alto; int lineas = 0; bool primera = true;
    for (int i = 0; i < n; i++) {
        if (s[i] == '\r') continue;
        if (s[i] == '\n') { ancho = std::max(ancho, x + std::max(fin, 0.f)); x = 0; fin = 0; primera = true; al = (float)alto; lineas++; continue; }
        const Signo *g = signo(l, s[i]); if (!g) continue;
        float a = g->a; if (primera) a = std::max(a, 0.f); else x += l.hueco + fin;
        x += a + g->b; fin = g->c; al = std::max(al, g->ch); primera = false;
    }
    m[0] = std::max(ancho, x + std::max(fin, 0.f)); m[1] = al + lineas * alto;
}
void letraPinta(int lt, int f, const uint16_t *s, int n, int alto, float x, float y, uint32_t c, float giro, float ox, float oy, float ex, float ey) {
    const Letra &l = letras[f]; const float co = std::cos(giro), se = std::sin(giro); float px = 0, py = 0; bool primera = true;
    for (int i = 0; i < n; i++) {
        if (s[i] == '\r') continue;
        if (s[i] == '\n') { px = 0; py += alto; primera = true; continue; }
        const Signo *g = signo(l, s[i]); if (!g) continue;
        px += primera ? std::max(g->a, 0.f) : l.hueco + g->a;
        const float qx = (px + g->cx - ox) * ex, qy = (py + g->cy - oy) * ey;
        if (g->w > 0 && g->h > 0) loteCuadro(lt, l.tex, x + qx * co - qy * se, y + qx * se + qy * co, g->w * ex, g->h * ey, g->x, g->y, g->w, g->h, c, giro, 0, 0, 0);
        px += g->b + g->c; primera = false;
    }
}

// ---- principio y fin ----
void pintaInicia(int a, int b) {
    panA = a; panB = b; escala = b / 768.f;
    for (int i = 0; i < kMax; i++) for (int k : {0, 1, 2, 0, 2, 3}) indices.push_back((uint16_t)(i * 4 + k));
#ifndef VITA
    glGenTextures(1, &texPan); pon(7, texPan); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, a, b, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenFramebuffers(1, &marcoPan); glBindFramebuffer(GL_FRAMEBUFFER, marcoPan); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texPan, 0);
#endif
    liso = programa(kLiso, 0, 1, "liso"); llano = programa(kLlano, 0, 1, "llano", kVertLlano);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
    aPantalla(); if (GLenum e = glGetError()) anota("ERROR: grafica sin preparar (%x)", e);
}
void pintaEmpieza() { pintaCuenta = PintaCuenta(); actual = 0; atado = false; if (midiendo) { glFinish(); tramo = 0; cosas.clear(); tAntes = reloj(); } }
void pintaAcaba() {
    prepara();
    if (midiendo) {
        tramoFin();
        if (++medidos == 1 && midiendo > 2) for (auto &t : tramos) { t.ms = 0; t.veces = 0; }  // el primero puede llevar un programa por estrenar
        if (medidos == midiendo) { double s = 0; for (auto &t : tramos) { anota("tramo %d: %.2f ms %s", (int)(&t - &tramos[0]), t.ms / std::max(t.veces, 1), t.que.c_str()); s += t.ms / std::max(t.veces, 1); } anota("tramos: %.2f ms en total, media de %d cuadros", s, midiendo); midiendo = 0; }
    }
    if (GLenum e = glGetError()) { static int n = 0; if (n++ < 20) anota("ERROR grafico %x", e); }
#ifndef VITA
    glBindFramebuffer(GL_READ_FRAMEBUFFER, marcoPan); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, panA, panB, 0, 0, panA, panB, GL_COLOR_BUFFER_BIT, GL_NEAREST);
#endif
}
void pintaFoto(std::vector<uint8_t> &r) {
    std::vector<uint8_t> b((size_t)panA * panB * 4); r.resize(b.size()); prepara(); glFinish(); aPantalla(); atado = false; glReadPixels(0, 0, panA, panB, GL_RGBA, GL_UNSIGNED_BYTE, b.data());
    for (int y = 0; y < panB; y++) memcpy(&r[(size_t)y * panA * 4], &b[(size_t)(panB - 1 - y) * panA * 4], (size_t)panA * 4);
    for (size_t i = 3; i < r.size(); i += 4) r[i] = 255;
}
double pintaBytes() { return bytes / 1048576; }
