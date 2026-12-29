// Banco de pruebas en PC: el mismo juego traducido, con guion de pulsaciones y fotos.
// Uso: trashtv_pc <carpeta del juego> <carpeta de partidas> [--cuadros N] [--foto a,b-c/paso carpeta] [--guion archivo] [--tam AxB] [--ver] [--azar N] [--nivel N] [--registro archivo] [--wav archivo]
// Guion: lineas "cuadro botones duracion", con botones de mando (A B X Y ST SE L R AR AB IZ DE RT LT) unidos por +.
#define SDL_MAIN_HANDLED
#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <sstream>

#include "audio/sonido.h"
#include "datos/paquete.h"
#include "grafica/foto.h"
#include "grafica/fuentes.h"
#include "grafica/gl.h"
#include "grafica/pinta.h"
#include "rt/plataforma.h"
#include "tipos.h"

void entrada_juego(Obj *args);
extern void (*alLanzar)(Obj *);
const char *buscaGL();

static FILE *registro;
void anota(const char *f, ...) {
    char b[2000]; va_list v; va_start(v, f); vsnprintf(b, sizeof b, f, v); va_end(v);
    fprintf(stderr, "%s\n", b); if (registro) { fprintf(registro, "%s\n", b); fflush(registro); }
}
bool leeArchivo(const std::string &r, std::vector<uint8_t> &b) {
    FILE *f = fopen(r.c_str(), "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); b.resize(n > 0 ? n : 0);
    bool ok = fread(b.data(), 1, b.size(), f) == b.size(); fclose(f); return ok;
}
struct Trozos { FILE *f; };
Trozos *abreTrozos(const std::string &r) { FILE *f = fopen(r.c_str(), "rb"); return f ? new Trozos{f} : nullptr; }
void cierraTrozos(Trozos *t) { fclose(t->f); delete t; }
bool leeTrozo(Trozos *t, uint64_t p, void *d, size_t n) { return !_fseeki64(t->f, (long long)p, SEEK_SET) && fread(d, 1, n, t->f) == n; }
static std::atomic<bool> mide{false}; static int azar = -1, cuadro, hasta = 1 << 30, A = 960, B = 544; static bool ver; static const char *perfil; static SDL_Window *ventana;
static std::set<int> fotos; static std::string dirFotos;
struct Pulsa { int de, a, b; }; static std::vector<Pulsa> guion;
using Reloj = std::chrono::steady_clock;
static Reloj::time_point t0, t1, t2; static double sLog, sPin, mLog, mPin; static int nCua;
static double ms(Reloj::time_point a, Reloj::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); }
int32_t plataformaMilis() { return azar >= 0 ? azar + cuadro * 16 : (int32_t)SDL_GetTicks(); }
static int recorre; static bool todos; static std::map<std::pair<int, int>, int> cruzadas; static std::set<int> visitados;
// --recorre N: cada N cuadros cruza una salida del nivel (la menos usada; las que llevan a un nivel sin visitar, primero).
static void pasea() {
    if (!recorre || cuadro % recorre) return;
    int nivel, d[16]; int k = std::min(16, salida_juego(-1, &nivel, d, 16)); if (!nivel) return;
    visitados.insert(nivel);
    if (!k) {  // se acaba de otra forma (grua, tele, jefe): se salta al primero sin visitar
        int s = 1; while (s <= 73 && (visitados.count(s) || s == 2 || s == 30 || s == 32 || s == 34 || s == 49 || s == 69)) s++;
        if (s > 73) { if (!todos) anota("recorre: visitados todos"); todos = true; s = 22; }
        anota("recorre: cuadro %d, el nivel %d no tiene salida directa, salto al %d (%d niveles vistos)", cuadro, nivel, s, (int)visitados.size());
        visitados.insert(s); salta_juego(s); return;
    }
    int mejor = 0, coste = 1 << 30;
    for (int i = 0; i < k; i++) { const int c = cruzadas[{nivel, d[i]}] * 2 + (visitados.count(d[i]) ? 1 : 0); if (c < coste) { coste = c; mejor = i; } }
    cruzadas[{nivel, d[mejor]}]++;
    anota("recorre: cuadro %d, del %d al %d (de %d salidas, %d niveles vistos, monton %.1f MiB, imagenes %.1f)", cuadro, nivel, d[mejor], k, (int)visitados.size(), memoria.bytes / 1048576.0, pintaBytes());
    salida_juego(mejor, &nivel, d, 16);
}
int plataformaEmpieza() {
    cuadro++; if (cuadro > hasta) return -1;
    SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) return -1;
    int b = 0;
    for (auto &p : guion) if (p.b >> 24) { if (cuadro == p.de) arma_tactil = p.b >> 20 & 7; } else if (cuadro >= p.de && cuadro < p.a) b |= p.b;
    if (ver) {
        const Uint8 *k = SDL_GetKeyboardState(nullptr);
        static const int t[][2] = {{SDL_SCANCODE_UP, 1}, {SDL_SCANCODE_DOWN, 2}, {SDL_SCANCODE_LEFT, 4}, {SDL_SCANCODE_RIGHT, 8}, {SDL_SCANCODE_RETURN, 0x10}, {SDL_SCANCODE_BACKSPACE, 0x20},
            {SDL_SCANCODE_Z, 0x1000}, {SDL_SCANCODE_X, 0x2000}, {SDL_SCANCODE_C, 0x4000}, {SDL_SCANCODE_V, 0x8000}, {SDL_SCANCODE_A, 0x100}, {SDL_SCANCODE_S, 0x200}};
        for (auto &x : t) if (k[x[0]]) b |= x[1];
    }
    pasea();
    mandos[0].botones = b & 0xffff; mandos[0].ejes[5] = b & 0x400000 ? 1.f : 0.f; mandos[0].ejes[4] = b & 0x800000 ? 1.f : 0.f;
    t0 = Reloj::now(); mide = perfil; return 1;
}
static int volcar = -1, medir = -1; static FILE *wav; static double msMezcla, maxMezcla;
static void graba() {  // sin tarjeta de sonido: lo de cada cuadro, a un archivo
    if (!wav) return;
    int16_t b[735 * 2]; while (sonidoCarga()) {}
    const auto a = Reloj::now(); mezcla(b, 735); const double m = ms(a, Reloj::now()); msMezcla += m; maxMezcla = std::max(maxMezcla, m); fwrite(b, 1, sizeof b, wav);
}
static void cierraWav() {
    if (!wav) return;
    const uint32_t n = (uint32_t)ftell(wav) - 44; uint32_t c[11] = {0x46464952, n + 36, 0x45564157, 0x20746d66, 16, 0x20001, kSalida, kSalida * 4, 0x100004, 0x61746164, n};
    fseek(wav, 0, SEEK_SET); fwrite(c, 1, 44, wav); fclose(wav); wav = nullptr; anota("sonido: mezcla %.3f ms de media, %.3f como mucho", msMezcla / std::max(1, cuadro), maxMezcla);
}
void plataformaMitad() { mide = false; if (cuadro == medir) pintaMide(20, [] { return SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency(); }); t1 = Reloj::now(); pintaVuelca(cuadro == volcar ? dirFotos : ""); }
void plataformaAcaba() {
    graba(); t2 = Reloj::now(); const double l = ms(t0, t1), p = ms(t1, t2); sLog += l; sPin += p; mLog = std::max(mLog, l); mPin = std::max(mPin, p); nCua++;
    if (!guion.empty() && cuadro % 50 == 0) anota("donde %d: %s", cuadro, donde_juego().c_str());
    if (cuadro % 300 == 0) {
        anota("cuadro %d: logica %.2f ms (max %.1f), dibujo %.2f ms (max %.1f) | %d tandas, %d cuadros, %d lienzos, %d efectos | imagenes %.1f MiB | objetos %.1f MiB, %u, %d limpiezas", cuadro, sLog / nCua, mLog, sPin / nCua, mPin,
              pintaCuenta.tandas, pintaCuenta.cuadros, pintaCuenta.lienzos, pintaCuenta.efectos, pintaBytes(), memoria.bytes / 1048576.0, (unsigned)memoria.objetos, memoria.limpiezas);
        if (wav) { anota("voces filtradas por tanda: %.1f", sonidoPartes[7] / 300.0); sonidoPartes[7] = 0; const EstadoSonido x = sonidoEstado(); anota("sonido: %d voces, %d mezcladas, %d musicas, %d tarde", x.voces, x.mezcladas, x.flujos, x.tarde); }
        sLog = sPin = mLog = mPin = 0; nCua = 0;
    }
    if (fotos.count(cuadro)) { std::vector<uint8_t> f; pintaFoto(f); char n[300]; snprintf(n, sizeof n, "%s/f%05d.png", dirFotos.c_str(), cuadro); if (!guardaPng(n, f.data(), A, B)) anota("no se pudo guardar %s", n); }
    if (ver) SDL_GL_SwapWindow(ventana);
}
// ---- perfil: cada medio milisegundo se mira por donde va el juego ----
static std::vector<uint64_t> muestras; static HANDLE principal; static int perfilDesde = 420;
static DWORD WINAPI espia(void *) {
    timeBeginPeriod(1);
    if (auto f = (UINT(WINAPI *)(UINT))(void *)GetProcAddress(LoadLibraryA("winmm.dll"), "timeBeginPeriod")) f(1);
    // Espera activa y a ratos desiguales: con Sleep las muestras caian siempre cuando el juego tambien dormia.
    for (unsigned z = 1;;) { z = z * 1664525 + 1013904223; LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); do QueryPerformanceCounter(&b); while ((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart < 60 + (z >> 26)); if (!mide || cuadro < perfilDesde) continue;
        CONTEXT c; c.ContextFlags = CONTEXT_CONTROL; SuspendThread(principal); if (GetThreadContext(principal, &c)) muestras.push_back(c.Rip); ResumeThread(principal); }
}
static LONG WINAPI caida(EXCEPTION_POINTERS *e) {  // de donde viene una caida: tools/perfil.py --pila <registro> <exe>
    const uint64_t b = (uint64_t)GetModuleHandle(nullptr); anota("CAIDA %lx en %llx (dato %llx), cuadro %d", e->ExceptionRecord->ExceptionCode, (unsigned long long)(e->ContextRecord->Rip - b), (unsigned long long)e->ExceptionRecord->ExceptionInformation[1], cuadro);
    std::string l = "pila"; const uint64_t *p = (const uint64_t *)e->ContextRecord->Rsp; char t[30]; int n = 0;
    for (int i = 0; i < 1500 && n < 40; i++) if (p[i] > b && p[i] < b + (16u << 20)) { snprintf(t, sizeof t, " %llx", (unsigned long long)(p[i] - b)); l += t; n++; }
    anota("%s", l.c_str()); _Exit(9);
}
static void excepcion(Obj *o) {
    static int n = 0; if (n++ >= 40) return;
    std::string m; if (asignable(o->k, &K_System_Exception)) m = texto_de(((O_System_Exception *)o)->f_mensaje);
    anota("excepcion en el cuadro %d: %s %s", cuadro, o->k->nombre, m.c_str());
    if (getenv("PARA")) __builtin_trap();
}
int main(int n, char **v) {
    if (n < 3) { puts("trashtv_pc <carpeta del juego> <carpeta de partidas> [opciones]"); return 1; }
    rutaDatos = v[1]; rutaGuardar = v[2];
    static const std::map<std::string, int> bot = {{"A", 0x1000}, {"B", 0x2000}, {"X", 0x4000}, {"Y", 0x8000}, {"ST", 0x10}, {"SE", 0x20}, {"L", 0x100}, {"R", 0x200}, {"AR", 1}, {"AB", 2}, {"IZ", 4}, {"DE", 8}, {"RT", 0x400000}, {"LT", 0x800000},
        {"T0", 0x1000000}, {"T1", 0x1100000}, {"T2", 0x1200000}, {"T3", 0x1300000}, {"T4", 0x1400000}, {"T5", 0x1500000}, {"T6", 0x1600000}, {"T7", 0x1700000}};  // T: tocar el margen de esa arma
    for (int i = 3; i < n; i++) {
        std::string o = v[i];
        if (o == "--ver") { ver = true; continue; }
        if (o == "--humo-prueba") { humo_prueba = 1; continue; }
        if (o == "--humo-original") { humo_rapido = false; continue; }
        if (i + 1 >= n) { printf("opcion a medias: %s\n", v[i]); return 1; }
        const char *a = v[++i];
        if (o == "--cuadros") hasta = atoi(a);
        else if (o == "--foto") {
            std::stringstream s(a); std::string x; dirFotos = i + 1 < n ? v[++i] : ".";
            while (std::getline(s, x, ',')) { int p, q, c; if (sscanf(x.c_str(), "%d-%d/%d", &p, &q, &c) == 3) for (; p <= q; p += c) fotos.insert(p); else fotos.insert(atoi(x.c_str())); }
        } else if (o == "--guion") {
            FILE *f = fopen(a, "r"); if (!f) { puts("falta el guion"); return 1; }
            char l[200];
            while (fgets(l, sizeof l, f)) {
                int c, d, m = 0; char b[100]; if (sscanf(l, "%d %99s %d", &c, b, &d) != 3) continue;
                std::stringstream s(b); std::string x;
                while (std::getline(s, x, '+')) { auto q = bot.find(x); if (q == bot.end()) { printf("boton raro: %s\n", x.c_str()); return 1; } m |= q->second; }
                guion.push_back({c, c + d, m});
            }
            fclose(f);
        } else if (o == "--tam") sscanf(a, "%dx%d", &A, &B);
        else if (o == "--azar") azar = atoi(a);
        else if (o == "--pak") { if (!paqueteAbre(a)) { printf("no se puede abrir %s\n", a); return 1; } }
        else if (o == "--wav") { wav = fopen(a, "wb"); sonidoCuenta = true; if (wav) fseek(wav, 44, SEEK_SET); }
        else if (o == "--perfil") { perfil = a; muestras.reserve(1 << 20); DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &principal, 0, FALSE, DUPLICATE_SAME_ACCESS); CreateThread(nullptr, 0, espia, nullptr, 0, nullptr); }
        else if (o == "--perfil-desde") perfilDesde = atoi(a);
        else if (o == "--volcar") volcar = atoi(a);
        else if (o == "--medir") medir = atoi(a);
        else if (o == "--nivel") nivel_prueba = atoi(a);
        else if (o == "--recorre") recorre = atoi(a);
        else if (o == "--registro") registro = fopen(a, "w");
        else { printf("opcion rara: %s\n", o.c_str()); return 1; }
    }
    SetUnhandledExceptionFilter(caida); SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO)) { printf("SDL: %s\n", SDL_GetError()); return 1; }
    ventana = SDL_CreateWindow("Trash TV (prueba)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, A, B, SDL_WINDOW_OPENGL | (ver ? 0 : SDL_WINDOW_HIDDEN));
    if (!ventana || !SDL_GL_CreateContext(ventana)) { printf("GL: %s\n", SDL_GetError()); return 1; }
    SDL_GL_SetSwapInterval(ver);
    if (const char *f = buscaGL()) { printf("falta %s\n", f); return 1; }
    anota("grafica: %s", (const char *)glGetString(GL_RENDERER));
    alLanzar = excepcion;
    pintaInicia(A, B);
    fuentesInicia("third_party/fuentes");
    entrada_juego(nuevo_arr(&K_string_arr, 0));
    anota("fin en el cuadro %d", cuadro);
    if (perfil) { mide = false; if (FILE *f = fopen(perfil, "w")) { fprintf(f, "%llx\n", (unsigned long long)GetModuleHandle(nullptr)); for (uint64_t m : muestras) fprintf(f, "%llx\n", (unsigned long long)m); fclose(f); } }
    cierraWav(); fflush(nullptr); _Exit(0);
}
int32_t plataformaMicros() { LARGE_INTEGER f, a; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); return (int32_t)(a.QuadPart * 1000000 / f.QuadPart); }
void plataformaDuerme(int us) { Sleep((us + 999) / 1000); }
static DWORD WINAPI deFondo(void *f) { ((void (*)())f)(); return 0; }
Dibujante *plataformaLetraSistema(int) { return nullptr; }   // solo existen en la consola
void plataformaLista(const std::string &c, std::vector<std::string> &v) {
    WIN32_FIND_DATAA d; const HANDLE h = FindFirstFileA((c + "/*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return;
    do v.push_back(d.cFileName); while (FindNextFileA(h, &d));
    FindClose(h);
}
bool plataformaHilo(void (*f)()) { return CreateThread(nullptr, 0, deFondo, (void *)f, 0, nullptr); }
