// Trash TV para PS Vita: arranque, mandos, tactil y bloqueo a 60 FPS.
#include <malloc.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <psp2/touch.h>
#include <vitaGL.h>
#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "audio/sonido.h"
#include "datos/paquete.h"
#include "grafica/foto.h"
#include "grafica/fuentes.h"
#include "grafica/pinta.h"
#include "rt/plataforma.h"
#include "tipos.h"

int _newlib_heap_size_user = 160 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;  // la logica traducida anida muchas llamadas
void entrada_juego(Obj *args);
extern void (*alLanzar)(Obj *);
#define BASE "ux0:data/trashtv"
#define TXT_(x) #x
#define TXT(x) TXT_(x)

static std::mutex cierraDiario, cierraArchivo; static std::string diario; static bool hiloDiario;
static void alArchivo(const std::string &s) {
    static bool primera = true; if (s.empty()) return;
    const SceUID d = sceIoOpen(BASE "/registro.txt", SCE_O_WRONLY | SCE_O_CREAT | (primera ? SCE_O_TRUNC : SCE_O_APPEND), 0666); primera = false;
    if (d >= 0) { sceIoWrite(d, s.data(), s.size()); sceIoClose(d); }
}
static void escribeDiario() { std::lock_guard<std::mutex> c(cierraArchivo); alArchivo(diario); diario.clear(); }
void anota(const char *f, ...) {
    char b[1024]; va_list v; va_start(v, f); int n = vsnprintf(b, sizeof b - 1, f, v); va_end(v);
    n = std::min(std::max(n, 0), (int)sizeof b - 2); b[n++] = '\n';
    std::lock_guard<std::mutex> c(cierraDiario); diario.append(b, n); if (!hiloDiario || !strncmp(b, "ERROR", 5) || !strncmp(b, "excepcion", 9)) escribeDiario();
}
// Escribir en la tarjeta puede parar 0,1 s: durante el juego lo hace un hilo sin prisa.
static int hiloEscribe(SceSize, void *) { for (;;) { sceKernelDelayThread(400000); std::string s; { std::lock_guard<std::mutex> c(cierraDiario); s.swap(diario); } std::lock_guard<std::mutex> c(cierraArchivo); alArchivo(s); } }
static void diarioAparte() { const SceUID h = sceKernelCreateThread("diario", hiloEscribe, 0xb0, 32 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr); if (h >= 0 && sceKernelStartThread(h, 0, nullptr) >= 0) hiloDiario = true; }
bool leeArchivo(const std::string &r, std::vector<uint8_t> &b) {
    SceUID d = sceIoOpen(r.c_str(), SCE_O_RDONLY, 0); if (d < 0) return false;
    SceOff n = sceIoLseek(d, 0, SCE_SEEK_END); sceIoLseek(d, 0, SCE_SEEK_SET); b.resize(n > 0 ? (size_t)n : 0);
    size_t p = 0; while (p < b.size()) { int k = sceIoRead(d, &b[p], b.size() - p); if (k <= 0) break; p += k; }
    sceIoClose(d); return p == b.size();
}
struct Trozos { SceUID d; };
Trozos *abreTrozos(const std::string &r) { SceUID d = sceIoOpen(r.c_str(), SCE_O_RDONLY, 0); return d >= 0 ? new Trozos{d} : nullptr; }
void cierraTrozos(Trozos *t) { sceIoClose(t->d); delete t; }
bool leeTrozo(Trozos *t, uint64_t pos, void *d, size_t n) {
    size_t p = 0; while (p < n) { int k = sceIoPread(t->d, (uint8_t *)d + p, n - p, (SceOff)(pos + p)); if (k <= 0) return false; p += k; }
    return true;
}
void plataformaLista(const std::string &c, std::vector<std::string> &v) {
    const SceUID d = sceIoDopen(c.c_str()); if (d < 0) return;
    SceIoDirent e; for (;;) { memset(&e, 0, sizeof e); if (sceIoDread(d, &e) <= 0) break; v.push_back(e.d_name); }
    sceIoDclose(d);
}
static double mib(size_t n) { return n / 1048576.0; }
static bool pruebas;  // solo el VPK de pruebas mira los archivos de prueba
static std::string prueba(const char *n) { std::vector<uint8_t> b; if (!pruebas || !leeArchivo(std::string(BASE "/") + n, b)) return ""; return std::string(b.begin(), b.end()); }

// ---- mandos ----
struct Pulsa { int de, a, b; }; static std::vector<Pulsa> guion; static std::vector<Pulsa> toques; static std::vector<int> fotos;  // archivo prueba.txt
static int cuadro, volcar = -1; static std::vector<int> medir;
static void leeMando() {
    static const unsigned bot[][2] = {{SCE_CTRL_UP, 1}, {SCE_CTRL_DOWN, 2}, {SCE_CTRL_LEFT, 4}, {SCE_CTRL_RIGHT, 8}, {SCE_CTRL_START, 0x10}, {SCE_CTRL_SELECT, 0x20},
        {SCE_CTRL_CROSS, 0x1000}, {SCE_CTRL_CIRCLE, 0x2000}, {SCE_CTRL_SQUARE, 0x4000}, {SCE_CTRL_TRIANGLE, 0x8000}};
    SceCtrlData c, e; memset(&c, 0, sizeof c); memset(&e, 0, sizeof e); c.lx = c.ly = c.rx = c.ry = 128;
    sceCtrlPeekBufferPositive(0, &c, 1); sceCtrlPeekBufferPositiveExt2(0, &e, 1);
    int b = 0; for (auto &x : bot) if (c.buttons & x[0]) b |= x[1];
    if (c.buttons & SCE_CTRL_LTRIGGER || e.buttons & (SCE_CTRL_LTRIGGER | SCE_CTRL_L1)) b |= 0x100;
    if (c.buttons & SCE_CTRL_RTRIGGER || e.buttons & (SCE_CTRL_RTRIGGER | SCE_CTRL_R1)) b |= 0x200;
    for (auto &p : guion) if (cuadro >= p.de && cuadro < p.a) b |= p.b;
    float x = (c.lx - 127.5f) / 127.5f, y = (127.5f - c.ly) / 127.5f; const float l = std::sqrt(x * x + y * y), k = l > .15f ? std::min(1.f, (l - .15f) / .75f) / l : 0; x *= k; y *= k;
    // Con R (rueda de armas) la cruceta tambien elige: la rueda del juego solo mira la palanca.
    if (b & 0x200 && b & 15) { x = (b & 8 ? 1.f : 0.f) - (b & 4 ? 1.f : 0.f); y = (b & 1 ? 1.f : 0.f) - (b & 2 ? 1.f : 0.f); }
    Mando &m = mandos[0]; m.botones = b; m.ejes[0] = x; m.ejes[1] = y;
    // Tactil: los margenes negros a los lados de la imagen son ocho botones, uno por arma (cuatro a cada lado).
    static bool antes = false; SceTouchData t; memset(&t, 0, sizeof t); bool hay = sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) > 0 && t.reportNum > 0;
    for (auto &p : toques) if (cuadro >= p.de && cuadro < p.de + 5) { hay = true; t.report[0].x = (SceInt16)(p.a * 2); t.report[0].y = (SceInt16)(p.b * 2); }
    if (hay && !antes) { const int tx = t.report[0].x / 2, f = std::clamp(t.report[0].y / 2 / 136, 0, 3); if (tx < 117) arma_tactil = f; else if (tx >= 960 - 117) arma_tactil = 4 + f; }
    antes = hay;
}

// ---- sonido: un hilo mezcla y otro, con menos prisa, lee de la tarjeta; los dos en el segundo nucleo ----
constexpr int kTanda = 512;
static std::atomic<uint32_t> usMezcla{0}, usPeor{0}, tandas{0}; static std::atomic<int> pico{0}, vivo{0};
static int hiloMezcla(SceSize, void *) {
    static int16_t b[2][kTanda * 2] __attribute__((aligned(64))); const int p = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, kTanda, kSalida, SCE_AUDIO_OUT_MODE_STEREO);
    if (p < 0) { anota("ERROR: no se abre la salida de sonido (%x)", p); return 0; }
    for (int i = 0;; i ^= 1) {
        const SceUInt64 a = sceKernelGetProcessTimeWide(); mezcla(b[i], kTanda); const uint32_t t = (uint32_t)(sceKernelGetProcessTimeWide() - a);
        usMezcla += t; tandas++; if (t > usPeor) usPeor = t;
        int m = 0; for (int k = 0; k < kTanda * 2; k += 7) m = std::max(m, std::abs((int)b[i][k])); if (m > pico) pico = m;
        sceAudioOutOutput(p, b[i]); vivo = 1;
    }
}
static int hiloLee(SceSize, void *) { for (;;) if (!sonidoCarga()) sceKernelDelayThread(10000); }
static void sonidoArranca() {
    if (!sonidoAbre()) return;
    const SceUID m = sceKernelCreateThread("mezcla", hiloMezcla, 0x40, 64 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr), l = sceKernelCreateThread("lee_sonido", hiloLee, 0xa0, 64 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr);
    if (m < 0 || l < 0) { anota("ERROR: hilos de sonido (%x %x)", m, l); return; }
    sceKernelStartThread(l, 0, nullptr); sceKernelStartThread(m, 0, nullptr);
}

// ---- cuadro ----
static SceUInt64 ini, t0, t1, sLog, sPin, sEnt, mLog, mPin; static int n, perdidos, ultimo;
static SceUInt64 ya() { return sceKernelGetProcessTimeWide(); }
static int azarFijo = -1;  // "azar N" en prueba.txt: partida repetible, como --azar en PC
int32_t plataformaMilis() { return azarFijo >= 0 ? azarFijo + cuadro * 16 : (int32_t)(ya() / 1000); }
static float anotaRecursos() {  // devuelve la carga del nucleo del juego
    static SceUInt64 antes[4], t; SceKernelSystemInfo s; memset(&s, 0, sizeof s); s.size = sizeof s; const SceUInt64 h = ya(); float c[4] = {-1, -1, -1, -1};
    if (sceKernelGetSystemInfo(&s) >= 0) for (int i = 0; i < 4; i++) { SceUInt64 q = *(SceUInt64 *)&s.cpuInfo[i].idleClock; if (t) c[i] = 100.f - 100.f * (q - antes[i]) / (h - t); antes[i] = q; }
    t = h; SceKernelFreeMemorySizeInfo m; memset(&m, 0, sizeof m); m.size = sizeof m; sceKernelGetFreeMemorySize(&m); struct mallinfo a = mallinfo();
    anota("recursos: nucleos %.0f/%.0f/%.0f/%.0f %%, monton %.1f MiB, libre RAM %.1f VRAM %.1f MiB, vgl libre VRAM %.1f RAM %.1f MiB, imagenes %.1f MiB, objetos %.1f MiB en %u, %d limpiezas | relojes %d/%d MHz",
          c[0], c[1], c[2], c[3], mib(a.uordblks), mib(m.size_user), mib(m.size_cdram), mib(vglMemFree(VGL_MEM_VRAM)), mib(vglMemFree(VGL_MEM_RAM)), pintaBytes(), mib(memoria.bytes), (unsigned)memoria.objetos, memoria.limpiezas, scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency());
    const EstadoSonido e = sonidoEstado(); const uint32_t k = tandas.exchange(0), us = usMezcla.exchange(0), peor = usPeor.exchange(0);
    anota("sonido: %.3f ms por cuadro (peor tanda %.2f), %d voces, %d mezcladas, %d musicas, %d tarde, nivel %d, efectos %.1f MiB%s", k ? us / 1000.0 / k * (kSalida / 60.0) / kTanda : 0.0, peor / 1000.0, e.voces, e.mezcladas, e.flujos, e.tarde, pico.exchange(0), mib(e.octetos), e.listo ? "" : " (cargando)");
    if (k) { const double f = kSalida / 60.0 / kTanda / 1000.0 / k; const uint32_t *q = sonidoPartes; anota("partes: preparar %.3f, descomprimir %.3f, filtrar %.3f (%.1f voces), mono %.3f, estereo %.3f, sala %.3f, salida %.3f ms", q[0] * f, q[1] * f, q[2] * f, (double)q[7] / k, q[3] * f, q[4] * f, q[5] * f, q[6] * f); memset(sonidoPartes, 0, sizeof sonidoPartes); }
    if (cargaImagenes.n) anota("imagenes cargadas: %d, leer %.2f ms y preparar %.2f ms cada una", cargaImagenes.n, cargaImagenes.lee / 1000.0 / cargaImagenes.n, cargaImagenes.crea / 1000.0 / cargaImagenes.n);
    cargaImagenes = {}; return c[0];
}
void plataformaDuerme(int us) { sceKernelDelayThread(us); }
static int deFondo(SceSize, void *a) { (*(void (**)())a)(); return 0; }
bool plataformaHilo(void (*f)()) { const SceUID h = sceKernelCreateThread("fondo", deFondo, 0xa8, 64 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr); return h >= 0 && sceKernelStartThread(h, sizeof f, &f) >= 0; }
int32_t plataformaMicros() { return (int32_t)sceKernelGetProcessTimeWide(); }
static void cargaTermina();
static void apuntaPrecarga();
int plataformaEmpieza() { cargaTermina(); cuadro++; leeMando(); t0 = ya(); if (!ini) { ini = t0; ultimo = sceDisplayGetVcount(); } return 1; }  // un paso por cuadro: 60 exactos
static double enMs() { return ya() / 1000.0; }
void plataformaMitad() { if (std::find(medir.begin(), medir.end(), cuadro) != medir.end()) pintaMide(20, enMs); t1 = ya(); pintaVuelca(cuadro == volcar ? BASE "/fotos" : ""); }
void plataformaAcaba() {
    const SceUInt64 t2 = ya(), l = t1 - t0, p = t2 - t1; sLog += l; sPin += p; mLog = std::max(mLog, l); mPin = std::max(mPin, p);
    if (std::find(fotos.begin(), fotos.end(), cuadro) != fotos.end()) { anota("donde %d: %s", cuadro, donde_juego().c_str()); std::vector<uint8_t> f; pintaFoto(f); char r[80]; snprintf(r, sizeof r, BASE "/fotos/f%05d.png", cuadro); if (!guardaPng(r, f.data(), 960, 544)) anota("no se pudo guardar %s", r); }
    const SceUInt64 e = ya(); vglSwapBuffers(GL_FALSE); if (sceDisplayGetVcount() == ultimo) sceDisplayWaitVblankStart(); sEnt += ya() - e;
    apuntaPrecarga();
    static int dichos; if (l + p > 25000 && dichos < 60) { dichos++; anota("tiron en %d: logica %.1f, dibujo %.1f, entrega %.1f ms, %d imagenes subidas", cuadro, l / 1000.0, p / 1000.0, (ya() - e) / 1000.0, pintaCuenta.subidas); }
    const int v = sceDisplayGetVcount(); if (v - ultimo > 1) perdidos += v - ultimo - 1;
    ultimo = v; n++;
    if (const SceUInt64 h = ya(); h - ini > 5000000) {
        const double lo = sLog / 1000.0 / n, pi = sPin / 1000.0 / n, en = sEnt / 1000.0 / n;
        anota("cuadro %d: fps %.2f, logica %.2f ms (max %.1f), dibujo %.2f ms (max %.1f), entrega %.2f ms, refrescos perdidos %d | %d tandas, %d cuadros, %d lienzos, %d efectos", cuadro, n * 1e6 / (h - ini), lo, mLog / 1000.0, pi, mPin / 1000.0, en, perdidos, pintaCuenta.tandas, pintaCuenta.cuadros, pintaCuenta.lienzos, pintaCuenta.efectos);
        const float carga = anotaRecursos();  // el dibujo tambien cuenta lo que se espera a la grafica: decide la carga real del nucleo
        if (perdidos > n / 50) anota("limite: %s", lo + pi + en < 17.5 ? "tirones sueltos (cargas)" : carga > 85 ? "[CPU-bound] hilo principal" : "[GPU-bound] el juego espera a la grafica");
        sLog = sPin = sEnt = mLog = mPin = 0; n = perdidos = 0; ini = ya();
    }
}
static void excepcion(Obj *o) {
    static int k = 0; if (k++ >= 40) return;
    std::string m; if (asignable(o->k, &K_System_Exception)) m = texto_de(((O_System_Exception *)o)->f_mensaje);
    anota("excepcion en el cuadro %d: %s %s", cuadro, o->k->nombre, m.c_str());
}
static void leePrueba() {  // prueba.txt: "nivel N", "azar N", "fotos a b c", o "cuadro botones(hex) duracion"
    std::string s = prueba("prueba.txt"); size_t p = 0;
    while (p < s.size()) {
        size_t q = s.find('\n', p); if (q == std::string::npos) q = s.size();
        std::string l = s.substr(p, q - p); p = q + 1; int a, d, e; unsigned b;
        if (sscanf(l.c_str(), "nivel %d", &a) == 1) nivel_prueba = a;
        else if (sscanf(l.c_str(), "toque %d %d %d", &a, &d, &e) == 3) toques.push_back({a, d, e});  // cuadro, x, y (de la pantalla)
        else if (l.rfind("variantes", 0) == 0) pruebaVariantes = 1;
        else if (sscanf(l.c_str(), "volcar %d", &a) == 1) volcar = a;
        else if (sscanf(l.c_str(), "azar %d", &a) == 1) azarFijo = a;
        else if (sscanf(l.c_str(), "medir %d", &a) == 1) medir.push_back(a);  // 20 cuadros desde ahi: tiempo de la grafica por lienzo
        else if (l.rfind("fotos ", 0) == 0) { const char *c = l.c_str() + 6; char *f; for (;;) { long x = strtol(c, &f, 10); if (f == c) break; fotos.push_back((int)x); c = f; } }
        else if (sscanf(l.c_str(), "%d %x %d", &a, &b, &d) == 3) guion.push_back({a, a + d, (int)b});
    }
    if (!s.empty()) { sceIoMkdir(BASE "/fotos", 0777); anota("AVISO: hay ordenes de prueba (%d pulsaciones, %d fotos, nivel %d)", (int)guion.size(), (int)fotos.size(), nivel_prueba); }
}
static void banco() {  // pruebas: cuanto cuesta pintar una capa entera segun el programa, la mezcla y la imagen (10 capas por cuadro, 10 cuadros)
    anota("banco: la mezcla rapida se aparta %g de la sencilla", sonidoPrueba());
    const int A = 728, B = 544; GLuint t[4], f[2]; glActiveTexture(GL_TEXTURE0); glGenTextures(4, t); glGenFramebuffers(2, f);
    auto filtro = [] { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); };
    for (int i = 0; i < 2; i++) { glBindTexture(GL_TEXTURE_2D, t[i]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, A, B, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr); filtro(); glBindFramebuffer(GL_FRAMEBUFFER, f[i]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t[i], 0); glViewport(0, 0, A, B); glClearColor(.2f, .3f, .4f, .5f); glClear(GL_COLOR_BUFFER_BIT); }
    { std::vector<uint8_t> d(1024 * 1024, 0x5a); glBindTexture(GL_TEXTURE_2D, t[2]); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 1024, 1024, 0, (GLsizei)d.size(), d.data()); filtro();
      d.resize(1024 + 1024 * 1024); glBindTexture(GL_TEXTURE_2D, t[3]); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_PALETTE8_RGBA8_OES, 1024, 1024, 0, (GLsizei)d.size(), d.data()); filtro(); }
    static const char *v = "attribute vec2 pos;\nattribute vec2 uv;\nattribute vec4 col;\nvarying vec2 vUv;\nvarying vec4 vCol;\nvoid main() {\ngl_Position = vec4(pos, 0.0, 1.0);\nvUv = uv;\nvCol = col;\n}\n";
    static const char *const g[][2] = {
        {"normal", "uniform sampler2D s0;\nvarying vec2 vUv;\nvarying vec4 vCol;\nvoid main() {\ngl_FragColor = texture2D(s0, vUv) * vCol;\n}\n"},
        {"media", "uniform sampler2D s0;\nvarying vec2 vUv;\nvarying vec4 vCol;\nvoid main() {\nhalf4 a = half4(texture2D(s0, vUv));\nhalf4 b = half4(vCol);\ngl_FragColor = a * b;\n}\n"},
        {"baja", "uniform sampler2D s0;\nvarying vec2 vUv;\nvarying vec4 vCol;\nvoid main() {\nfixed4 a = fixed4(texture2D(s0, vUv));\nfixed4 b = fixed4(vCol);\ngl_FragColor = a * b;\n}\n"},
        {"sin color", "uniform sampler2D s0;\nvarying vec2 vUv;\nvarying vec4 vCol;\nvoid main() {\ngl_FragColor = texture2D(s0, vUv);\n}\n"},
        {"solo color", "uniform sampler2D s0;\nvarying vec2 vUv;\nvarying vec4 vCol;\nvoid main() {\ngl_FragColor = vCol;\n}\n"}};
    static const float q[] = {-1, -1, 0, 0, 1, -1, 1, 0, 1, 1, 1, 1, -1, 1, 0, 1}; static const uint8_t c[] = {255, 255, 255, 200, 255, 255, 255, 200, 255, 255, 255, 200, 255, 255, 255, 200}; static const uint16_t ix[] = {0, 1, 2, 0, 2, 3};
    glDisable(GL_DEPTH_TEST); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, q); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, q + 2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, 4, c); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    for (auto &x : g) {
        GLuint h[2] = {glCreateShader(GL_VERTEX_SHADER), glCreateShader(GL_FRAGMENT_SHADER)}, p = glCreateProgram(); const char *o[2] = {v, x[1]}; vglSetSemanticBindingMode(VGL_MODE_SHADER_PAIR);
        for (int i = 0; i < 2; i++) { glShaderSource(h[i], 1, &o[i], nullptr); glCompileShader(h[i]); GLint k = 0; glGetShaderiv(h[i], GL_COMPILE_STATUS, &k); if (!k) { char m[600] = ""; glGetShaderInfoLog(h[i], sizeof m, nullptr, m); anota("banco: %s no compila: %s", x[0], m); } glAttachShader(p, h[i]); }
        glBindAttribLocation(p, 0, "pos"); glBindAttribLocation(p, 1, "uv"); glBindAttribLocation(p, 2, "col"); glLinkProgram(p); glUseProgram(p);
        std::string r; char m[60]; static const char *const im[] = {"lienzo", "dxt5", "paleta"};
        for (int z = 0; z < 2; z++) for (int k = 0; k < 3; k++) for (int capas : {0, 10}) {
            if (z) glEnable(GL_BLEND); else glDisable(GL_BLEND);
            glBindTexture(GL_TEXTURE_2D, t[k + 1]); static double vacio; glFinish(); const SceUInt64 a = sceKernelGetProcessTimeWide();
            for (int n = 0; n < 10; n++) { glBindFramebuffer(GL_FRAMEBUFFER, f[0]); glViewport(0, 0, A, B); glClear(GL_COLOR_BUFFER_BIT); for (int j = 0; j < capas; j++) glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, ix); glFinish(); }
            const double ms = (sceKernelGetProcessTimeWide() - a) / 10000.0; if (!capas) vacio = ms; else { snprintf(m, sizeof m, " %s%s %.2f;", im[k], z ? "+mezcla" : "", (ms - vacio) / 10); r += m; if (!z && !k) { snprintf(m, sizeof m, " (vacio %.2f)", vacio); r += m; } }
        }
        anota("banco %s, ms por capa de %dx%d:%s | %d MHz", x[0], A, B, r.c_str(), scePowerGetGpuClockFrequency());
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glBindTexture(GL_TEXTURE_2D, 0);
}
// La portada y su barra mientras se carga (app0:carga.dat, 960x544 RGBA comprimido; la pone tools/livearea.py). Sin ella, barra sobre negro.
static GLuint portadaTex, portadaProg; static uint32_t cargaOctetos; 
constexpr float kParteGraficos = .65f;      // en la .74, 3,1 de los 4,5 s se van en preparar los graficos
constexpr uint32_t kOctetosCarga = 4502486;  // lo que lee el juego hasta el menu (si cambia, la barra solo va algo desajustada)
static uint32_t cargaPrevista = kOctetosCarga;   // mas lo que se trae de antemano
static std::vector<uint8_t> portadaPuntos; static SceUID portadaBloque = -1, portadaHilo = -1; static uint32_t *portadaPantalla; static std::atomic<bool> portadaSigue{false};
static void cajaDirecta(int x, int y, int w, int h, uint32_t abgr) { for (int j = y; j < y + h; j++) std::fill_n(portadaPantalla + j * 960 + x, w, abgr); }
// Mientras vitaGL arranca no se puede dibujar con ella: la barra va directa a la pantalla, desde otro hilo.
static int hiloBarra(SceSize, void *) {
    const SceUInt64 a = sceKernelGetProcessTimeWide();
    while (portadaSigue) { cajaDirecta(240, 508, (int)(480 * kParteGraficos * std::min(1.f, (sceKernelGetProcessTimeWide() - a) / 3100000.f)), 12, 0xff2e54e0); sceDisplayWaitVblankStart(); }
    return 0;
}
static void cargaAntes() {
    SceUID d = sceIoOpen("app0:carga.dat", SCE_O_RDONLY, 0); std::vector<uint8_t> z;
    if (d >= 0) { const int n = (int)sceIoLseek(d, 0, SCE_SEEK_END); sceIoLseek(d, 0, SCE_SEEK_SET); if (n > 0) { z.resize(n); if (sceIoRead(d, z.data(), n) != n) z.clear(); } sceIoClose(d); }
    uLongf hay = 960 * 544 * 4; if (!z.empty()) { portadaPuntos.resize(hay); if (uncompress(portadaPuntos.data(), &hay, z.data(), z.size()) != Z_OK || hay != portadaPuntos.size()) portadaPuntos.clear(); }
    portadaBloque = sceKernelAllocMemBlock("portada", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 2 * 1024 * 1024, nullptr); void *m = nullptr;
    if (portadaBloque < 0 || sceKernelGetMemBlockBase(portadaBloque, &m) < 0) return;
    portadaPantalla = (uint32_t *)m;
    if (portadaPuntos.empty()) cajaDirecta(0, 0, 960, 544, 0xff000000); else memcpy(portadaPantalla, portadaPuntos.data(), portadaPuntos.size());
    cajaDirecta(238, 506, 484, 16, 0xff000000); cajaDirecta(240, 508, 480, 12, 0xff332e38);
    SceDisplayFrameBuf f = {sizeof f, portadaPantalla, 960, SCE_DISPLAY_PIXELFORMAT_A8B8G8R8, 960, 544}; sceDisplaySetFrameBuf(&f, SCE_DISPLAY_SETBUF_NEXTFRAME);
    portadaSigue = true; portadaHilo = sceKernelCreateThread("barra", hiloBarra, 0x60, 16 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr); if (portadaHilo >= 0) sceKernelStartThread(portadaHilo, 0, nullptr);
}
static void cargaPinta(float parte) {
    static const float q[] = {-1, -1, 0, 1, 1, -1, 1, 1, 1, 1, 1, 0, -1, 1, 0, 0}; static const uint16_t ix[] = {0, 1, 2, 0, 2, 3};
    // Se llama en mitad de la carga del juego: todo lo que se toca se deja como estaba.
    GLint prog, tex, marco, vista[4]; GLfloat color[4]; const GLboolean mezcla = glIsEnabled(GL_BLEND);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex); glGetIntegerv(GL_FRAMEBUFFER_BINDING, &marco); glGetIntegerv(GL_VIEWPORT, vista); glGetFloatv(GL_COLOR_CLEAR_VALUE, color);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, 960, 544); glDisable(GL_BLEND); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    if (portadaProg) {
        glUseProgram(portadaProg); glBindTexture(GL_TEXTURE_2D, portadaTex); glDisableVertexAttribArray(2); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, q); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, q + 2); glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, ix);
    }
    glEnable(GL_SCISSOR_TEST);
    auto caja = [](int x, int y, int w, int h, float r, float g, float b) { glScissor(x, y, w, h); glClearColor(r, g, b, 1); glClear(GL_COLOR_BUFFER_BIT); };
    caja(238, 22, 484, 16, 0, 0, 0); caja(240, 24, 480, 12, .22f, .18f, .20f); caja(240, 24, (int)(480 * std::min(std::max(parte, 0.f), 1.f)), 12, .88f, .33f, .18f);
    glDisable(GL_SCISSOR_TEST); vglSwapBuffers(GL_FALSE);
    glBindFramebuffer(GL_FRAMEBUFFER, marco); glViewport(vista[0], vista[1], vista[2], vista[3]); glClearColor(color[0], color[1], color[2], color[3]); if (mezcla) glEnable(GL_BLEND);
    glUseProgram(prog); glBindTexture(GL_TEXTURE_2D, tex); glEnableVertexAttribArray(2);
}
static void cargaAvanza(uint32_t octetos) {
    cargaOctetos += octetos; cargaPinta(kParteGraficos + (1 - kParteGraficos) * cargaOctetos / cargaPrevista);
}
static void cargaEmpieza() {
    portadaSigue = false; if (portadaHilo >= 0) { sceKernelWaitThreadEnd(portadaHilo, nullptr, nullptr); sceKernelDeleteThread(portadaHilo); }
    if (!portadaPuntos.empty()) {
        glGenTextures(1, &portadaTex); glBindTexture(GL_TEXTURE_2D, portadaTex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 960, 544, 0, GL_RGBA, GL_UNSIGNED_BYTE, portadaPuntos.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        const char *o[2] = {"attribute vec2 pos;\nattribute vec2 uv;\nvarying vec2 vUv;\nvoid main() {\ngl_Position = vec4(pos, 0.0, 1.0);\nvUv = uv;\n}\n",
                            "uniform sampler2D s0;\nvarying vec2 vUv;\nvoid main() {\ngl_FragColor = texture2D(s0, vUv);\n}\n"};
        portadaProg = glCreateProgram(); vglSetSemanticBindingMode(VGL_MODE_SHADER_PAIR);
        for (int i = 0; i < 2; i++) { GLuint h = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER); glShaderSource(h, 1, &o[i], nullptr); glCompileShader(h); glAttachShader(portadaProg, h); glDeleteShader(h); }
        glBindAttribLocation(portadaProg, 0, "pos"); glBindAttribLocation(portadaProg, 1, "uv"); glLinkProgram(portadaProg); glBindTexture(GL_TEXTURE_2D, 0);
    }
    std::vector<uint8_t>().swap(portadaPuntos);
    for (int i = 0; i < 3; i++) cargaPinta(kParteGraficos);
    glFinish(); if (portadaBloque >= 0) { sceDisplayWaitVblankStart(); sceKernelFreeMemBlock(portadaBloque); portadaBloque = -1; }
}
// Lo que se leyo al entrar en la partida la ultima vez (precarga.txt, un nombre por linea): se trae mientras avanza la barra.
constexpr size_t kTopeAdelanto = 24u << 20; constexpr size_t kEntradaPartida = 100;   // dibujos en un solo cuadro: solo al entrar desde el menu
static std::string precargaHay;
static void precarga() {
    SceUID d = sceIoOpen(BASE "/precarga.txt", SCE_O_RDONLY, 0); if (d < 0) return;
    char t[4096]; for (int n; (n = sceIoRead(d, t, sizeof t)) > 0 && precargaHay.size() < 256 * 1024;) precargaHay.append(t, n);
    sceIoClose(d);
    std::vector<std::string> v; for (size_t p = 0, q; (q = precargaHay.find('\n', p)) != std::string::npos; p = q + 1) v.push_back(precargaHay.substr(p, q - p));
    const SceUInt64 a = sceKernelGetProcessTimeWide(); const uint32_t antes = cargaPrevista;
    paqueteAdelanta(v, kTopeAdelanto, cargaPrevista, cargaAvanza);
    anota("de antemano: %u dibujos, %.1f MiB en %.0f ms", (unsigned)v.size(), (cargaPrevista - antes) / 1048576.0, (sceKernelGetProcessTimeWide() - a) / 1000.0);
}
// Tras cada cuadro: si ha sido la entrada a la partida, se apunta lo que pidio.
static void apuntaPrecarga() {
    const std::vector<std::string> v = paqueteApuntados(); if (v.size() < kEntradaPartida) return;
    std::string t; for (const std::string &s : v) t += s + '\n';
    if (t == precargaHay) return;
    precargaHay = t;
    SceUID d = sceIoOpen(BASE "/precarga.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666); if (d >= 0) { sceIoWrite(d, t.data(), t.size()); sceIoClose(d); }
}
// Antes del primer cuadro del juego: fuera la portada.
static void cargaTermina() {
    if (!paqueteAlLeer) return;
    paqueteAlLeer = nullptr; paqueteApuntados(); anota("carga: fin, %u octetos, %.0f ms", (unsigned)cargaOctetos, sceKernelGetProcessTimeWide() / 1000.0);
    cargaPinta(1); glFinish(); if (portadaProg) { glDeleteProgram(portadaProg); glDeleteTextures(1, &portadaTex); portadaProg = portadaTex = 0; }
}
int main() {
    uint32_t fp; __asm__ volatile("vmrs %0, fpscr" : "=r"(fp)); fp &= ~(3u << 24); __asm__ volatile("vmsr fpscr, %0" : : "r"(fp));  // mismos decimales que en PC
    for (const char *d : {"ux0:data", BASE, BASE "/partida", BASE "/partida/TrashTVSaves", BASE "/graficos"}) sceIoMkdir(d, 0777);
    SceIoStat st; pruebas = sceIoGetstat("app0:pruebas.txt", &st) >= 0;
    anota("[version] port " TXT(VERSION_PORT) ", VPK de %s", pruebas ? "pruebas" : "jugar");
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG); sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    rutaDatos = BASE; rutaGuardar = BASE "/partida";
    // La proporcion de la Vita, con la altura para la que se hizo el juego.
    if (sceIoGetstat(BASE "/partida/TrashTVSaves/Options", &st) < 0) { SceUID d = sceIoOpen(BASE "/partida/TrashTVSaves/Options", SCE_O_WRONLY | SCE_O_CREAT, 0666); static const char o[] = "1355\r\n768\r\nTrue\r\nFalse\r\n100\r\n100\r\nTrue\r\n"; if (d >= 0) { sceIoWrite(d, o, sizeof o - 1); sceIoClose(d); } }
    // Los relojes mas altos que se pueden pedir sin plugin: hacen falta para los 60 cuadros (gastan mas bateria).
    scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166);
    leePrueba();
    cargaAntes();
    vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    {  // lo primero que se pinta debe ser un lienzo: si es la pantalla, en Vita3K los lienzos ya no reciben nada (medido con "banco")
        GLuint t, f; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
        glViewport(0, 0, 16, 16); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, 960, 544);
    }
    cargaEmpieza(); paqueteAlLeer = cargaAvanza;
    anota("grafica lista: VRAM %.1f MiB, libre %.1f", mib(vglMemTotal(VGL_MEM_VRAM)), mib(vglMemFree(VGL_MEM_VRAM)));
    if (prueba("prueba.txt").find("banco") != std::string::npos) banco();
    if (!paqueteAbre(BASE "/datos.pak")) { anota("ERROR: falta " BASE "/datos.pak (lo crea el convertidor en el PC)"); sceKernelDelayThread(3000000); sceKernelExitProcess(0); }
    precarga();
    diarioAparte(); sonidoCuenta = pruebas; sonidoArranca(); alLanzar = excepcion; pintaInicia(960, 544); fuentesInicia("app0:fuentes");
    anota("programa basico listo, %.0f ms desde el inicio", ya() / 1000.0);
    entrada_juego(nuevo_arr(&K_string_arr, 0));
    anota("fin en el cuadro %d", cuadro);
    sceKernelExitProcess(0); return 0;
}
