// Funciones internas de la biblioteca basica propia (src/cs/Sistema.cs).
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <ctime>

#include "tipos.h"
#include "rt/plataforma.h"

static Clase *kt(Obj *t) { return ((TipoObj *)nn(t))->c; }
static size_t tamElem(Clase *k) { return k->elem->flags & 1 ? k->elem->tam : sizeof(Obj *); }
static Cad *S(Obj *o) { return (Cad *)nn(o); }

Obj *n_System_Object_GetType(Obj *o) { return tipo_de(nn(o)->k); }
Obj *n_System_Object_MemberwiseClone(Obj *o) {
    Clase *k = nn(o)->k;
    if (k->flags & 8) { Arr *a = (Arr *)o, *b = (Arr *)(a->dims ? nuevo_md(k, a->largos(), a->dims) : nuevo_arr(k, a->n)); memcpy(b->d(), a->d(), a->n * tamElem(k)); return b; }
    Obj *r = nuevo(k);
    memcpy((void *)(r + 1), (void *)(o + 1), k->flags & 1 ? k->tam : k->tam - sizeof(Obj));
    return r;
}
uint8_t n_System_ValueType_IgualBits(Obj *a, Obj *b) { return a->k == b->k && !memcmp(caja(a), caja(b), a->k->tam); }
int32_t n_System_ValueType_HashBits(Obj *a) { uint32_t h = 17; uint8_t *p = (uint8_t *)caja(a); for (uint32_t i = 0; i < a->k->tam; i++) h = h * 31 + p[i]; return (int32_t)h; }

// ---- enumeraciones ----
Obj *n_System_Enum_ToString(Obj *o) {
    Clase *k = nn(o)->k; long long v = 0; int t = k->tam;
    memcpy(&v, caja(o), t);
    for (int i = 0; i < k->nen; i++) if (!memcmp(&k->en[i].v, &v, t)) return cad_de(k->en[i].nombre);
    if (t < 8) v = (long long)((unsigned long long)v << (64 - 8 * t)) >> (64 - 8 * t);
    char b[32]; snprintf(b, sizeof b, "%lld", v);
    return cad_de(b);
}
Obj *n_System_Enum_Busca(Obj *t, Obj *s, uint8_t sinCaja) {
    Clase *k = kt(t); std::string x = texto_de(s);
    while (!x.empty() && x.back() == ' ') x.pop_back();
    while (!x.empty() && x[0] == ' ') x.erase(0, 1);
    for (int i = 0; i < k->nen; i++) if (!(sinCaja ? strcasecmp(k->en[i].nombre, x.c_str()) : strcmp(k->en[i].nombre, x.c_str()))) return en_caja(k, &k->en[i].v);
    char *f; long long v = strtoll(x.c_str(), &f, 10);
    return x.empty() || *f ? nullptr : en_caja(k, &v);
}

// ---- numeros y texto ----
// Como .NET: tantas cifras significativas, sin ceros de sobra, y con E a partir de 10^cifras o por debajo de 10^-5.
static Obj *numero(double v, int cifras) {
    if (std::isnan(v)) return cad_de("NaN");
    if (std::isinf(v)) return cad_de(v > 0 ? "Infinity" : "-Infinity");
    if (v == 0) return cad_de("0");
    char b[40], o[60]; snprintf(b, sizeof b, "%.*e", cifras - 1, v);
    char *e = strchr(b, 'e'); int x = atoi(e + 1); *e = 0;
    std::string d; for (char *p = b; *p; p++) if (*p >= '0' && *p <= '9') d += *p;
    while (d.size() > 1 && d.back() == '0') d.pop_back();
    std::string r = v < 0 ? "-" : "";
    if (x >= cifras || x < -5) { r += d[0]; if (d.size() > 1) r += "." + d.substr(1); snprintf(o, sizeof o, "E%c%02d", x < 0 ? '-' : '+', abs(x)); r += o; }
    else if (x < 0) r += "0." + std::string(-x - 1, '0') + d;
    else { if ((int)d.size() <= x + 1) r += d + std::string(x + 1 - d.size(), '0'); else r += d.substr(0, x + 1) + "." + d.substr(x + 1); }
    return cad_de(r.c_str());
}
Obj *n_System_Int32_Texto(int32_t v) { char b[16]; snprintf(b, sizeof b, "%d", (int)v); return cad_de(b); }
Obj *n_System_Int64_Texto(int64_t v) { char b[32]; snprintf(b, sizeof b, "%lld", (long long)v); return cad_de(b); }
Obj *n_System_Single_Texto(float v) { return numero(v, 7); }
Obj *n_System_Double_Texto(double v) { return numero(v, 15); }
uint8_t n_System_Double_Lee(Obj *s, iptr v) {
    std::string x = texto_de(s);
    while (!x.empty() && (x.back() == ' ' || x.back() == '\r' || x.back() == '\t')) x.pop_back();
    size_t i = 0; while (i < x.size() && (x[i] == ' ' || x[i] == '\t')) i++;
    std::string y; for (; i < x.size(); i++) if (x[i] != ',') { if (!strchr("+-.eE0123456789", x[i])) return 0; y += x[i]; }
    char *f; double d = strtod(y.c_str(), &f);
    if (y.empty() || *f) return 0;
    *(double *)v = d; return 1;
}
Obj *n_System_String_CreateString(Obj *, uint16_t c, int32_t n) { Cad *r = (Cad *)nueva_cad(n); for (int i = 0; i < n; i++) r->c[i] = c; return r; }
uint16_t n_System_String_get_Chars(Obj *o, int32_t i) { Cad *c = S(o); if ((uint32_t)i >= (uint32_t)c->n) lanza(E_INDICE); return c->c[i]; }
Obj *n_System_String_Une(Obj *a, Obj *b) {
    Cad *x = (Cad *)a, *y = (Cad *)b; int n = x ? x->n : 0, m = y ? y->n : 0; Cad *r = (Cad *)nueva_cad(n + m);
    if (n) memcpy(r->c, x->c, n * 2);
    if (m) memcpy(r->c + n, y->c, m * 2);
    return r;
}
uint8_t n_System_String_Iguales(Obj *a, Obj *b) { if (a == b) return 1; if (!a || !b) return 0; Cad *x = (Cad *)a, *y = (Cad *)b; return x->n == y->n && !memcmp(x->c, y->c, x->n * 2); }
Obj *n_System_String_Trozo(Obj *o, int32_t i, int32_t n) { Cad *c = S(o); if (i < 0 || n < 0 || i > c->n - n) lanza(E_RANGO); Cad *r = (Cad *)nueva_cad(n); memcpy(r->c, c->c + i, n * 2); return r; }
int32_t n_System_String_Halla(Obj *o, Obj *s, int32_t desde) { Cad *c = S(o), *x = S(s); for (int i = desde; i + x->n <= c->n; i++) if (!memcmp(c->c + i, x->c, x->n * 2)) return i; return -1; }
int32_t n_System_String_HallaAtras(Obj *o, Obj *s) { Cad *c = S(o), *x = S(s); for (int i = c->n - x->n; i >= 0; i--) if (!memcmp(c->c + i, x->c, x->n * 2)) return i; return -1; }
static Obj *caso(Obj *o, bool alto) {
    Cad *c = S(o), *r = (Cad *)nueva_cad(c->n);
    for (int i = 0; i < c->n; i++) {
        const uint16_t x = c->c[i];
        const bool l = (x >= 'a' && x <= 'z') || (x >= 0xe0 && x <= 0xfe && x != 0xf7), u = (x >= 'A' && x <= 'Z') || (x >= 0xc0 && x <= 0xde && x != 0xd7);
        r->c[i] = alto && l ? x - 32 : !alto && u ? x + 32 : x;
    }
    return r;
}
Obj *n_System_String_ToUpperInvariant(Obj *o) { return caso(o, true); }
Obj *n_System_String_ToLowerInvariant(Obj *o) { return caso(o, false); }
int32_t n_System_String_GetHashCode(Obj *o) { Cad *c = S(o); uint32_t h = 5381; for (int i = 0; i < c->n; i++) h = h * 33 ^ c->c[i]; return (int32_t)h; }

// ---- listas ----
int32_t n_System_Array_GetLength(Obj *o, int32_t i) { Arr *a = (Arr *)nn(o); if (i < 0 || i >= (a->dims ? a->dims : 1)) lanza(E_INDICE); return a->dims ? a->largos()[i] : a->n; }
int32_t n_System_Array_Total(Obj *o) { return ((Arr *)nn(o))->n; }
void n_System_Array_Mueve(Obj *s, int32_t si, Obj *d, int32_t di, int32_t n) {
    Arr *a = (Arr *)nn(s), *b = (Arr *)nn(d);
    if (n < 0 || si < 0 || di < 0 || si > a->n - n || di > b->n - n) lanza(E_ARGUMENTO);
    const size_t t = tamElem(a->k);
    if (t != tamElem(b->k)) lanza(E_MOLDE);
    memmove(b->d() + di * t, a->d() + si * t, n * t);
}
void n_System_Array_Borra(Obj *o, int32_t i, int32_t n) { Arr *a = (Arr *)nn(o); if (i < 0 || n < 0 || i > a->n - n) lanza(E_INDICE); size_t t = tamElem(a->k); memset(a->d() + i * t, 0, n * t); }
int32_t n_System_Runtime_CompilerServices_RuntimeHelpers_get_OffsetToStringData() { return offsetof(Cad, c); }
int32_t n_System_Runtime_CompilerServices_RuntimeHelpers_GetHashCode(Obj *o) { return (int32_t)((uptr)o >> 3); }
#ifdef HAY_System_RuntimeFieldHandle
void n_System_Runtime_CompilerServices_RuntimeHelpers_InitializeArray(Obj *o, V_System_RuntimeFieldHandle h) { Arr *a = (Arr *)nn(o); memcpy(a->d(), (void *)h.f_value, a->n * tamElem(a->k)); }
#endif
Obj *n_System_Type_GetTypeFromHandle(V_System_RuntimeTypeHandle h) { return tipo_de((Clase *)h.f_value); }
Obj *n_System_RuntimeType_Nom(Obj *t, uint8_t entero) { Clase *k = kt(t); return cad_de(entero && k->ns[0] ? (std::string(k->ns) + "." + k->nombre).c_str() : k->nombre); }

// ---- avisos (delegados) ----
static std::vector<Obj *> partes(Obj *x) { Arr *l = (Arr *)((Deleg *)x)->lista; return l ? std::vector<Obj *>(l->o(), l->o() + l->n) : std::vector<Obj *>{x}; }
static Obj *junta(Clase *k, const std::vector<Obj *> &v) {
    if (v.empty()) return nullptr;
    if (v.size() == 1) return v[0];
    Arr *l = (Arr *)nuevo_arr(&K_object_arr, (iptr)v.size());
    memcpy(l->o(), v.data(), v.size() * sizeof(Obj *));
    Deleg *d = (Deleg *)nuevo(k); d->lista = l;
    return d;
}
Obj *n_System_Delegate_Combine(Obj *a, Obj *b) {
    if (!a) return b;
    if (!b) return a;
    auto v = partes(a), w = partes(b); v.insert(v.end(), w.begin(), w.end());
    return junta(a->k, v);
}
Obj *n_System_Delegate_Remove(Obj *a, Obj *b) {
    if (!a || !b) return a;
    auto igual = [](Obj *p, Obj *q) { Deleg *x = (Deleg *)p, *y = (Deleg *)q; return x->k == y->k && x->f == y->f && x->obj == y->obj; };
    auto v = partes(a), w = partes(b);
    for (int i = (int)v.size() - (int)w.size(); i >= 0; i--) {
        size_t j = 0;
        while (j < w.size() && igual(v[i + j], w[j])) j++;
        if (j == w.size()) { v.erase(v.begin() + i, v.begin() + i + w.size()); return junta(a->k, v); }
    }
    return a;
}

// ---- cuentas y reloj ----
float n_System_Math_Abs__r4(float v) { return std::fabs(v); }
double n_System_Math_Abs__r8(double v) { return std::fabs(v); }
double n_System_Math_Sqrt(double v) { return std::sqrt(v); }
double n_System_Math_Sin(double v) { return std::sin(v); }
double n_System_Math_Cos(double v) { return std::cos(v); }
double n_System_Math_Atan2(double y, double x) { return std::atan2(y, x); }
double n_System_Math_Pow(double a, double b) { return std::pow(a, b); }
double n_System_Math_Exp(double v) { return std::exp(v); }
double n_System_Math_Round(double v) { return std::nearbyint(v); }
int32_t n_System_Environment_get_TickCount() { return plataformaMilis(); }
Obj *n_System_DateTime_Reloj(uint8_t hora) { char b[64]; time_t t = time(nullptr); strftime(b, sizeof b, hora ? "%H:%M:%S" : "%Y-%m-%d", localtime(&t)); return cad_de(b); }
