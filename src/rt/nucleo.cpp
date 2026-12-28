// Nucleo: memoria, textos, tipos, excepciones y las funciones internas de la biblioteca .NET.
#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <map>
#include <set>
#include <vector>

#include "tipos.h"

extern const uint16_t lit_texto[]; extern const uint32_t lit_pos[];
extern const Raices raices[]; extern const int raices_n;
Obj *crea_exc(int c, Obj *m);

static_assert(offsetof(O_System_String, f__firstChar) == offsetof(Cad, c), "disposicion de textos");
static_assert(sizeof(O_System_Array) == sizeof(Arr), "disposicion de listas");
static_assert(offsetof(O_System_Delegate, est) == offsetof(Deleg, est), "disposicion de delegados");
static_assert(sizeof(Obj) % 8 == 0, "cabecera");

Marco *cima_exc;
Obj *exc_act;
Memoria memoria;
static std::vector<Obj *> todos, pila;
static bool barriendo;
static size_t leido, escrito;  // por donde va la limpieza a trozos

// ---- creacion ----
static Obj *aparta(Clase *k, size_t n, bool fijo = false) {
    Obj *o = (Obj *)calloc(1, n);
    if (!o) { anota("[RAM-bound] sin memoria para %s (%u bytes)", k->nombre, (unsigned)n); abort(); }
    o->k = k;
    if (fijo) o->marca = 1;  // permanente: ni se recorre ni se libera
    else if (barriendo) { o->marca = 1; todos.push_back(o); memoria.objetos++; memoria.bytes += n; memoria.desde += n; }  // nace a mitad de una limpieza: se queda
    else { todos.push_back(o); memoria.objetos++; memoria.bytes += n; memoria.desde += n; }
    return o;
}
Obj *nuevo(Clase *k) { return aparta(k, k->tam + (k->flags & 1 ? sizeof(Obj) : 0)); }
static size_t tamElem(Clase *k) { return k->elem->flags & 1 ? k->elem->tam : sizeof(Obj *); }
Obj *nuevo_arr(Clase *k, iptr n) {
    if (n < 0) lanza(E_DESBORDE);
    Arr *a = (Arr *)aparta(k, Arr::kCab + n * tamElem(k));
    a->n = (int32_t)n;
    return a;
}
Obj *nuevo_md(Clase *k, const int32_t *n, int dims) {
    size_t t = 1;
    for (int i = 0; i < dims; i++) { if (n[i] < 0) lanza(E_DESBORDE); t *= n[i]; }
    Arr *a = (Arr *)aparta(k, Arr::kCab + ((dims * 4 + 7) & ~7) + t * tamElem(k));
    a->n = (int32_t)t; a->dims = dims;
    memcpy(a->largos(), n, dims * 4);
    return a;
}
void *indice_md(Obj *o, const int32_t *i, int n, size_t tam) {
    Arr *a = (Arr *)nn(o);
    size_t p = 0;
    for (int j = 0; j < n; j++) { if ((uint32_t)i[j] >= (uint32_t)a->largos()[j]) lanza(E_INDICE); p = p * a->largos()[j] + i[j]; }
    return a->d() + p * tam;
}
Obj *nuevo_deleg(Clase *k, Obj *o, void *f, int est) { Deleg *d = (Deleg *)nuevo(k); d->f = f; d->obj = o; d->est = est; return d; }
Obj *en_caja(Clase *k, const void *v) { Obj *o = nuevo(k); memcpy(caja(o), v, k->tam); return o; }
void *saca_caja(Obj *o, Clase *k) {
    nn(o);
    auto base = [](Clase *c) { return c->flags & 4 ? c->elem : c; };
    if (o->k != k && base(o->k) != base(k)) lanza(E_MOLDE, k->nombre);
    return caja(o);
}

// ---- textos ----
static Obj *cadCon(int n, bool fijo) { Cad *c = (Cad *)aparta(&K_System_String, offsetof(Cad, c) + (n + 1) * 2, fijo); c->n = n; return c; }
Obj *nueva_cad(int n) { if (n < 0) lanza(E_RANGO); return cadCon(n, false); }
Obj *cad_de(const char *s) {  // UTF-8 a UTF-16
    std::vector<uint16_t> v;
    for (const uint8_t *p = (const uint8_t *)s; *p;) {
        uint32_t c = *p++;
        int m = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        if (m) c &= 0x3f >> m;
        while (m-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
        if (c > 0xffff) { c -= 0x10000; v.push_back(0xd800 | c >> 10); v.push_back(0xdc00 | (c & 0x3ff)); } else v.push_back((uint16_t)c);
    }
    Cad *r = (Cad *)nueva_cad((int)v.size());
    if (!v.empty()) memcpy(r->c, v.data(), v.size() * 2);
    return r;
}
std::string texto_de(Obj *o) {
    std::string s;
    if (!o) return s;
    Cad *c = (Cad *)o;
    for (int i = 0; i < c->n; i++) {
        uint32_t u = c->c[i];
        if (u >= 0xd800 && u < 0xdc00 && i + 1 < c->n) u = 0x10000 + ((u & 0x3ff) << 10 | (c->c[++i] & 0x3ff));
        if (u < 0x80) s += (char)u;
        else if (u < 0x800) { s += (char)(0xc0 | u >> 6); s += (char)(0x80 | (u & 63)); }
        else if (u < 0x10000) { s += (char)(0xe0 | u >> 12); s += (char)(0x80 | (u >> 6 & 63)); s += (char)(0x80 | (u & 63)); }
        else { s += (char)(0xf0 | u >> 18); s += (char)(0x80 | (u >> 12 & 63)); s += (char)(0x80 | (u >> 6 & 63)); s += (char)(0x80 | (u & 63)); }
    }
    return s;
}
Obj *literal(int i) {
    const uint16_t *p = lit_texto + lit_pos[i];
    int n = p[0] | p[1] << 16;
    Cad *c = (Cad *)cadCon(n, true);
    memcpy(c->c, p + 2, n * 2);
    return lit_obj[i] = c;
}
void ini_clase(Clase *k) { k->ini = 1; if (k->cctor) k->cctor(); }

// ---- tipos ----
static bool varia(Clase *x, Clase *a);
void *const *itf(Clase *k, Clase *i) {
    static struct { Clase *k, *i; void *const *t; } memo[256];
    auto &m = memo[((uptr)k >> 4 ^ (uptr)i >> 3) & 255];
    if (m.k == k && m.i == i) return m.t;
    void *const *t = nullptr;
    for (int j = 0; j < k->nitf && !t; j++) if (k->itf[j].k == i) t = k->itf[j].t;
    for (int j = 0; j < k->nitf && !t && i->nargs; j++) if (varia(k->itf[j].k, i)) t = k->itf[j].t;
    if (!t) { anota("falta la interfaz %s en %s", i->nombre, k->nombre); lanza(E_MOLDE, i->nombre); }
    m = {k, i, t};
    return t;
}
static bool varia(Clase *x, Clase *a) {  // interfaz generica con argumentos compatibles
    if (x->nargs != a->nargs || strcmp(x->gen, a->gen)) return false;
    for (int j = 0; j < a->nargs; j++) if (x->args[j] != a->args[j] && ((x->args[j]->flags | a->args[j]->flags) & 1 || !asignable(x->args[j], a->args[j]))) return false;
    return true;
}
bool asignable(Clase *de, Clase *a) {
    if (de == a) return true;
    if (a->flags & 8 && de->flags & 8) return de->elem == a->elem || (!(de->elem->flags & 1) && !(a->elem->flags & 1) && asignable(de->elem, a->elem));
    if (!(a->flags & 2)) { for (Clase *k = de->padre; k; k = k->padre) if (k == a) return true; return a == &K_System_Object; }
    for (int i = 0; i < de->nitf; i++) if (de->itf[i].k == a) return true;
    if (!a->nargs) return false;
    if (varia(de, a)) return true;
    for (int i = 0; i < de->nitf; i++) if (varia(de->itf[i].k, a)) return true;
    return false;
}
Obj *tipo_de(Clase *k) {
    if (!k->tipo) { k->tipo = aparta(&K_System_RuntimeType, K_System_RuntimeType.tam, true); ((TipoObj *)k->tipo)->c = k; }
    return k->tipo;
}

// ---- excepciones ----
void relanza(Obj *o) {
    exc_act = o;
    if (!cima_exc) { anota("excepcion sin capturar: %s", o->k->nombre); abort(); }
    longjmp(cima_exc->jb, 1);
}
void (*alLanzar)(Obj *);  // para que PC pueda decir donde nace una excepcion
void lanza_obj(Obj *o) { nn(o); if (alLanzar) alLanzar(o); relanza(o); }
void lanza(int c, const char *t) { Obj *o = crea_exc(c, t ? cad_de(t) : nullptr); if (alLanzar) alLanzar(o); relanza(o); }
void *sin_hacer(const char *n) {
    static std::set<const char *> dicho;
    alignas(16) static char cero[512];
    memset(cero, 0, sizeof cero);
    if (dicho.insert(n).second) anota("SIN HACER: %s", n);
    return cero;
}

// ---- limpieza ----
// Las imagenes y los sonidos que ya nadie nombra se sueltan aqui (en .NET lo hacian sus finalizadores).
void n_Vita_Motor_TexturaSuelta(int32_t t);
void n_Vita_Motor_CueSuelta(int32_t c);
static void alMorir(Obj *o) {
    if (o->k == &K_Microsoft_Xna_Framework_Graphics_Texture2D || o->k == &K_Microsoft_Xna_Framework_Graphics_RenderTarget2D) { if (int32_t i = ((O_Microsoft_Xna_Framework_Graphics_Texture *)o)->f_id) n_Vita_Motor_TexturaSuelta(i); }
    else if (o->k == &K_Microsoft_Xna_Framework_Audio_Cue) { if (int32_t i = ((O_Microsoft_Xna_Framework_Audio_Cue *)o)->f_id) n_Vita_Motor_CueSuelta(i); }
}
void marca(Obj *o) { if (o && !o->marca) { o->marca = 1; pila.push_back(o); } }
static void refsDe(Clase *k, char *b) { for (int i = 0; i < k->nrefs; i++) marca(*(Obj **)(b + k->refs[i])); }
// Tira lo que nadie usa, como mucho n objetos por cuadro para que no se note. Devuelve si ya acabo.
bool barreMemoria(size_t n) {
    if (!barriendo) return true;
    for (; n && leido < todos.size(); n--) {
        Obj *o = todos[leido++];
        if (o->marca) { o->marca = 0; todos[escrito++] = o; continue; }
        Clase *k = o->k;
        size_t t = k == &K_System_String ? offsetof(Cad, c) + (((Cad *)o)->n + 1) * 2 : k->flags & 8 ? ((Arr *)o)->d() - (char *)o + ((Arr *)o)->n * tamElem(k) : k->tam + (k->flags & 1 ? sizeof(Obj) : 0);
        memoria.bytes -= t; memoria.objetos--;
        alMorir(o);
        free(o);
    }
    if (leido < todos.size()) return false;
    todos.resize(escrito); barriendo = false; memoria.limpiezas++;
    return true;
}
// Marca lo que sigue en uso y empieza a tirar el resto (todo de golpe solo si se pide).
void limpia(void (*raicesMotor)(), bool entera) {
    barreMemoria(~(size_t)0);
    for (int i = 0; i < raices_n; i++) for (int j = 0; j < raices[i].n; j++) marca(*(Obj **)((char *)raices[i].base + raices[i].refs[j]));
    marca(exc_act);
    raicesMotor();
    while (!pila.empty()) {
        Obj *o = pila.back(); pila.pop_back();
        Clase *k = o->k;
        if (k->flags & 8) {
            Arr *a = (Arr *)o;
            if (!(k->elem->flags & 1)) for (int i = 0; i < a->n; i++) marca(a->o()[i]);
            else if (k->elem->nrefs) for (int i = 0; i < a->n; i++) refsDe(k->elem, a->d() + (size_t)i * k->elem->tam);
        } else refsDe(k, (char *)o + (k->flags & 1 ? sizeof(Obj) : 0));
    }
    memoria.desde = 0; barriendo = true; leido = escrito = 0;
    if (entera) barreMemoria(~(size_t)0);
}

