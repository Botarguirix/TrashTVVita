// Base sobre la que corre la logica traducida: objetos, textos, listas, excepciones y limpieza de memoria.
#pragma once
#include <setjmp.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>
#include <string>
#include <vector>

using iptr = intptr_t;
using uptr = uintptr_t;
struct Clase;
struct Obj { Clase *k; alignas(sizeof(void *)) uint32_t marca; };
struct Itf { Clase *k; void *const *t; };
struct Valor { const char *nombre; long long v; };
struct Clase {
    const char *nombre, *ns;
    Clase *padre, *elem;
    uint32_t tam, flags;  // 1 valor, 2 interfaz, 4 enumeracion, 8 lista, 16 abstracta
    void *const *vt; int nvt;
    const Itf *itf; int nitf;
    const uint16_t *refs; int nrefs;
    const char *gen; Clase *const *args; int nargs;
    const Valor *en; int nen;
    const uint16_t *pub; int npub;  // campos publicos con objetos (copias de los puntos de control)
    void (*cctor)(); void (*ctor)(Obj *);
    int ini; Obj *tipo;
};
struct Arr : Obj {
    int32_t n, dims;  // dims: 0 en listas normales; si no, numero de dimensiones y sus tamanos van delante de los datos
    int32_t *largos() { return (int32_t *)((char *)this + kCab); }
    char *d() { return (char *)this + kCab + ((dims * 4 + 7) & ~7); }
    Obj **o() { return (Obj **)d(); }
    static constexpr int kCab = (sizeof(Obj) + 8 + 7) & ~7;
};
struct Cad : Obj { int32_t n; uint16_t c[1]; };
struct Deleg : Obj { void *f; Obj *obj, *lista; int32_t est; };
struct TipoObj : Obj { Clase *c; };
struct Raices { void *base; const uint16_t *refs; int n; };

// ---- excepciones (sin las de C++: el formato de Vita no admite tantas tablas) ----
struct Marco { Marco *prev; jmp_buf jb; };
extern Marco *cima_exc;
extern Obj *exc_act;
#ifdef _WIN32
#define SJ(b) _setjmp(b, 0)
#else
#define SJ(b) setjmp(b)
#endif
#define MARCO(i) (x##i.prev = cima_exc, cima_exc = &x##i)
#define CON_CAPTURA __attribute__((optimize("O0"), noinline))
enum { E_NULO, E_INDICE, E_MOLDE, E_CERO, E_DESBORDE, E_NOSOPORTADO, E_ARGUMENTO, E_RANGO, E_ARGNULO, E_OPERACION };
[[noreturn]] void lanza(int c, const char *txt = nullptr);
[[noreturn]] void lanza_obj(Obj *o);
[[noreturn]] void relanza(Obj *o);
void *sin_hacer(const char *nombre);  // avisa una vez y devuelve ceros
void anota(const char *f, ...);       // la da cada plataforma

// ---- objetos ----
Obj *nuevo(Clase *k);
Obj *nuevo_arr(Clase *k, iptr n);
Obj *nuevo_md(Clase *k, const int32_t *n, int dims);
Obj *nuevo_deleg(Clase *k, Obj *o, void *f, int est);
Obj *en_caja(Clase *k, const void *v);
Obj *nueva_cad(int n);
Obj *cad_de(const char *s);
std::string texto_de(Obj *s);
Obj *literal(int i);
extern Obj *lit_obj[];
#define LIT(i) (lit_obj[i] ? lit_obj[i] : literal(i))
void ini_clase(Clase *k);
#define INI(K) do { if (__builtin_expect(!K.ini, 0)) ini_clase(&K); } while (0)
bool asignable(Clase *de, Clase *a);
void *const *itf(Clase *k, Clase *i);
Obj *tipo_de(Clase *k);
void *saca_caja(Obj *o, Clase *k);
void *indice_md(Obj *a, const int32_t *i, int n, size_t tam);
inline void *caja(Obj *o) { return o + 1; }
inline bool es(Obj *o, Clase *k) { return o && (o->k == k || asignable(o->k, k)); }
inline Obj *si_es(Obj *o, Clase *k) { return es(o, k) ? o : nullptr; }
inline Obj *castea(Obj *o, Clase *k) { if (o && !es(o, k)) lanza(E_MOLDE, k->nombre); return o; }
inline Obj *nn(Obj *o) { if (__builtin_expect(!o, 0)) lanza(E_NULO); return o; }
inline iptr pp(iptr p) { if (__builtin_expect(!p, 0)) lanza(E_NULO); return p; }
template <class T> inline T &elem(Obj *o, iptr i) {
    Arr *a = (Arr *)nn(o);
    if (__builtin_expect((uptr)i >= (uptr)a->n, 0)) lanza(E_INDICE);
    return ((T *)((char *)a + Arr::kCab))[i];
}

// ---- limpieza de memoria: solo al final de un cuadro, cuando no hay logica a medias ----
struct Memoria { size_t bytes, objetos, desde; int limpiezas; };
extern Memoria memoria;
void marca(Obj *o);
void limpia(void (*raicesMotor)(), bool entera);
bool barreMemoria(size_t n);

// ---- numeros con el mismo resultado que en PC ----
inline float f_bits(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
inline double d_bits(uint64_t v) { double f; memcpy(&f, &v, 8); return f; }
inline int32_t f2i(double v) { return v > -2147483649.0 && v < 2147483648.0 ? (int32_t)v : INT32_MIN; }
inline int64_t f2l(double v) { return v >= -9223372036854775808.0 && v < 9223372036854775808.0 ? (int64_t)v : INT64_MIN; }
inline uint64_t f2ul(double v) { return v < 9223372036854775808.0 ? (uint64_t)f2l(v) : (uint64_t)f2l(v - 9223372036854775808.0) ^ (1ull << 63); }
inline uint32_t f2u(double v) { return (uint32_t)f2l(v); }
template <class C, class A, class B> inline C div_ent(A a, B b) {
    C x = (C)a, y = (C)b;
    if (!y) lanza(E_CERO);
    if (std::is_signed<C>::value && y == (C)-1) { if (x == std::numeric_limits<C>::min()) lanza(E_DESBORDE); return (C)-x; }
    return x / y;
}
template <class C, class A, class B> inline C rem_ent(A a, B b) {
    C x = (C)a, y = (C)b;
    if (!y) lanza(E_CERO);
    return std::is_signed<C>::value && y == (C)-1 ? 0 : x % y;
}
template <class C, class A, class B> inline C ovf_add(A a, B b) { C r; if (__builtin_add_overflow((C)a, (C)b, &r)) lanza(E_DESBORDE); return r; }
template <class C, class A, class B> inline C ovf_sub(A a, B b) { C r; if (__builtin_sub_overflow((C)a, (C)b, &r)) lanza(E_DESBORDE); return r; }
template <class C, class A, class B> inline C ovf_mul(A a, B b) { C r; if (__builtin_mul_overflow((C)a, (C)b, &r)) lanza(E_DESBORDE); return r; }
template <class C, class A> inline C ovf_conv(A a) {
    if constexpr (std::is_floating_point<A>::value) {
        double t = std::trunc((double)a), lo = (double)std::numeric_limits<C>::min(), hi = std::ldexp(1.0, std::numeric_limits<C>::digits);
        if (!(t >= lo && t < hi)) lanza(E_DESBORDE);
        return (C)t;
    } else {
        C r;
        if (__builtin_add_overflow(a, (A)0, &r)) lanza(E_DESBORDE);
        return r;
    }
}

Obj *n_System_Object_MemberwiseClone(Obj *o);
extern bool jugando;      // la pantalla de juego se ha dibujado en este cuadro
int armas_juego(int *lleva);  // armas que tiene el jugador, un bit cada una; -1: no se esta jugando
bool texNegro(int t, int i);   // si es negro el pixel i de un fotograma de Content/videos
int salida_juego(int cruza, int *nivel, int *destinos, int max);  // pruebas: salidas del nivel; cruza la numero "cruza" (-1: ninguna)
void salta_juego(int nivel);  // pruebas: cargar otro nivel sin pasar por una salida
std::string mods_fuente(); void mods_fuente_siguiente();  // menu MODS (grafica/fuentes.cpp)
std::string donde_juego();   // pruebas: nivel, sitio del jugador y de la camara
Obj *boton_vita(Obj *s);     // A, B, X, Y del mando original con su nombre en la Vita
extern int arma_tactil;   // 0 a 7: arma tocada en la pantalla; -1: ninguna
extern int nivel_prueba;  // pruebas: nivel en el que entrar
extern bool humo_rapido;   // el humo del juego, calculado solo donde se ve (work/atajos/humo.cpp: reescribe codigo del juego y no se sube)
void humo(Obj *densidad, Obj *corriente, Obj *paredes, float columna, float dt, float maximo, float freno, int anchoG, int altoG);
extern int humo_prueba; void humo_echa(Obj *densidad, float columna);   // pruebas: humo a proposito
