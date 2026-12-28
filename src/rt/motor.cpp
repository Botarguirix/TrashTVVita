// Puente entre el sustituto de XNA (Vita.Motor en src/cs/Xna.cs) y el dibujo, los archivos y los mandos.
#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "audio/sonido.h"
#include "datos/paquete.h"
#include "grafica/pinta.h"
#include "rt/plataforma.h"
#include "tipos.h"

bool humo_rapido = true; int humo_prueba = 0;  // atajo del humo (work/atajos/humo.cpp, privado); sin ese archivo se usa el original

Mando mandos[4];
uint32_t teclas[8];
int raton[4];
std::string rutaDatos = ".", rutaGuardar = "guardar";
static void raicesNada() {}

// ---- archivos ----
static bool deGuardar(const std::string &r) { return r.rfind("guardar:", 0) == 0; }
bool leeDatos(const std::string &r, std::vector<uint8_t> &b) { return paqueteHay() ? paqueteLee(r, b) : leeArchivo(rutaDatos + "/" + r, b); }
static std::string real(Obj *o) {
    std::string r = texto_de(o);
    std::replace(r.begin(), r.end(), '\\', '/');
    if (r.rfind("guardar:", 0) == 0) return rutaGuardar + "/" + r.substr(8);
    return rutaDatos + "/" + r;
}
static void carpeta(const std::string &r) {
#ifdef _WIN32
    mkdir(r.c_str());
#else
    mkdir(r.c_str(), 0777);
#endif
}
static Obj *octetos(const std::vector<uint8_t> &b) { Arr *a = (Arr *)nuevo_arr(&K_u1_arr, (iptr)b.size()); if (!b.empty()) memcpy(a->d(), b.data(), b.size()); return a; }
void n_Vita_Motor_Anota(Obj *s) { anota("juego: %s", texto_de(s).c_str()); }
Obj *n_Vita_Motor_Lee(Obj *r) { std::string s = texto_de(r); std::replace(s.begin(), s.end(), '\\', '/'); std::vector<uint8_t> b; return (deGuardar(s) ? leeArchivo(real(r), b) : leeDatos(s, b)) ? octetos(b) : nullptr; }
void n_Vita_Motor_Guarda(Obj *r, Obj *d) {  // primero a un archivo aparte: si se corta la luz, la partida anterior sigue entera
    std::string p = real(r), t = p + ".nuevo"; Arr *a = (Arr *)nn(d);
    carpeta(rutaGuardar);
    for (size_t i = rutaGuardar.size(); (i = p.find('/', i + 1)) != std::string::npos;) carpeta(p.substr(0, i));
    FILE *f = fopen(t.c_str(), "wb"); if (!f) { anota("ERROR: no se puede guardar %s", p.c_str()); return; }
    bool ok = fwrite(a->d(), 1, a->n, f) == (size_t)a->n; ok = !fclose(f) && ok;
    if (!ok) { anota("ERROR: guardado incompleto de %s", p.c_str()); remove(t.c_str()); return; }
    remove(p.c_str()); if (rename(t.c_str(), p.c_str())) anota("ERROR: no se puede cambiar %s", p.c_str());
}
uint8_t n_Vita_Motor_Existe(Obj *r) { if (paqueteHay() && !deGuardar(texto_de(r))) return paqueteExiste(texto_de(r)); struct stat s; return !stat(real(r).c_str(), &s); }
Obj *n_Vita_Motor_Lista(Obj *r) {
    std::vector<std::string> v;
    if (paqueteHay()) paqueteLista(texto_de(r), v);
    else if (DIR *d = opendir(real(r).c_str())) { while (dirent *e = readdir(d)) if (e->d_name[0] != '.') v.push_back(e->d_name); closedir(d); }
    std::sort(v.begin(), v.end(), [](const std::string &a, const std::string &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
    Arr *a = (Arr *)nuevo_arr(&K_string_arr, (iptr)v.size());
    for (size_t i = 0; i < v.size(); i++) a->o()[i] = cad_de(v[i].c_str());
    return a;
}
Obj *n_Vita_Motor_Texto(Obj *b, int32_t i, int32_t n) { return cad_de(std::string(((Arr *)nn(b))->d() + i, n).c_str()); }
Obj *n_Vita_Motor_Octetos(Obj *s) { std::string t = texto_de(s); return octetos(std::vector<uint8_t>(t.begin(), t.end())); }

// ---- cuadro ----
int32_t n_Vita_Motor_EmpiezaCuadro() { sonidoCuadro(); return plataformaEmpieza(); }
void n_Vita_Motor_EntreLogicaYDibujo() { sonidoPublica(); plataformaMitad(); pintaEmpieza(); }
bool jugando;
// En los margenes negros, tocar un dibujo da ese arma (cuatro a cada lado). Solo se ven las que ya se tienen.
static void margenes() {
    static int edad = 0; if (arma_tactil < 0) edad = 0; else if (++edad > 10) arma_tactil = -1;  // un toque fuera del juego no se guarda
    int lleva; const int hay = armas_juego(&lleva); if (hay <= 0) return;
    static const char *const nom[8] = {"PickUpPistol", "DualSMGPickUp", "machineGunPickUp", "PickUpShotgun", "PickUpBow", "PickUpSticky", "C4PickUp", "PickUpTVRemote"};
    static int im[8], lote = 0; if (!lote) { lote = loteNuevo(); for (int i = 0; i < 8; i++) im[i] = texCarga(std::string("content/") + nom[i]); }
    loteEmpieza(lote);
    for (int i = 0; i < 8; i++) if (hay >> i & 1) {
        const float a = (float)texMide(im[i], false), b = (float)texMide(im[i], true), k = 110 / std::max(a, b); const uint32_t c = i == lleva ? 0xffffffff : 0x80808080;
        loteCuadro(lote, im[i], i < 4 ? 78.f : 1277.f, 96.f + 192 * (i & 3), a * k, b * k, 0, 0, a, b, c, 0, .5f, .5f, 0);
    }
    lienzo(0); loteAcaba(lote, 0 | 5 << 4 | 0 << 12 | 5 << 16, 1, 0, 0, 0);
}
void n_Vita_Motor_AcabaCuadro() {
    margenes(); pintaAcaba(); plataformaAcaba();
    // Nada del juego a medias en este punto (solo Run, que cuelga de Game.actual): se puede limpiar.
    if (barreMemoria(4000) && memoria.desde > 6u << 20) limpia(raicesNada, false);
}

// ---- mandos ----
int32_t n_Vita_Motor_PadBotones(int32_t p) { return (uint32_t)p < 4 ? mandos[p].botones : -1; }
float n_Vita_Motor_PadEje(int32_t p, int32_t e) { return (uint32_t)p < 4 ? mandos[p].ejes[e] : 0; }
void n_Vita_Motor_PadVibra(int32_t p, float a, float b) { if ((uint32_t)p < 4) { mandos[p].vibra[0] = a; mandos[p].vibra[1] = b; } }
uint32_t n_Vita_Motor_Teclas(int32_t i) { return teclas[i & 7]; }
int32_t n_Vita_Motor_Raton(int32_t q) { return raton[q & 3]; }

// ---- imagen ----
int32_t n_Vita_Motor_TexturaCarga(Obj *r) { return texCarga(texto_de(r)); }
int32_t n_Vita_Motor_TexturaNueva(int32_t w, int32_t h, uint8_t lz, uint8_t conserva, int32_t) { return texNueva(w, h, lz, conserva); }
void n_Vita_Motor_TexturaSuelta(int32_t t) { texSuelta(t); }
int32_t n_Vita_Motor_TexturaMide(int32_t t, uint8_t alto) { return texMide(t, alto); }
void n_Vita_Motor_TexturaLee(int32_t t, int32_t x, int32_t y, int32_t w, int32_t h, Obj *d, int32_t desde) { texLee(t, x, y, w, h, (uint32_t *)((Arr *)nn(d))->d() + desde); }
void n_Vita_Motor_TexturaPon(int32_t t, int32_t x, int32_t y, int32_t w, int32_t h, Obj *d, int32_t desde) { texPon(t, x, y, w, h, (uint32_t *)((Arr *)nn(d))->d() + desde); }
void n_Vita_Motor_Lienzo(int32_t t) { lienzo(t); }
void n_Vita_Motor_Limpia(uint32_t c, int32_t que, int32_t) { if (que & 1) limpiaLienzo(c); }
void n_Vita_Motor_Ventana(int32_t, int32_t, int32_t w, int32_t h) { pantallaMide(w, h); }
void n_Vita_Motor_Unidad(int32_t i, int32_t t) { unidad(i, t); }
void n_Vita_Motor_Muestreo(int32_t i, int32_t m) { muestreo(i, m); }
void n_Vita_Motor_Cuadro(int32_t l, int32_t t, float x, float y, float w, float h, float sx, float sy, float sw, float sh, uint32_t c, float giro, float ox, float oy, int32_t fx) { loteCuadro(l, t, x, y, w, h, sx, sy, sw, sh, c, giro, ox, oy, fx); }
int32_t n_Vita_Motor_LoteNuevo() { return loteNuevo(); }
void n_Vita_Motor_LoteSuelta(int32_t l) { loteSuelta(l); }
void n_Vita_Motor_LoteEmpieza(int32_t l) { loteEmpieza(l); }
void n_Vita_Motor_LoteAcaba(int32_t l, int32_t mezcla, int32_t muestra, int32_t plantilla, int32_t refer, int32_t e) { loteAcaba(l, mezcla, muestra, plantilla, refer, e); }
int32_t n_Vita_Motor_EfectoNuevo(Obj *r) { std::string s = texto_de(r); size_t i = s.find_last_of("/\\"); return efectoNuevo(i == std::string::npos ? s : s.substr(i + 1)); }
void n_Vita_Motor_EfectoSuelta(int32_t e) { efectoSuelta(e); }
int32_t n_Vita_Motor_EfectoParam(int32_t e, Obj *n) { return efectoParam(e, texto_de(n)); }
void n_Vita_Motor_Param(int32_t e, int32_t p, int32_t i, float v) { efectoPon(e, p, i, &v, 1); }
void n_Vita_Motor_ParamLista(int32_t e, int32_t p, Obj *l, int32_t n) { efectoPon(e, p, 0, (float *)((Arr *)nn(l))->d(), n); }
void n_Vita_Motor_ParamTextura(int32_t, int32_t, int32_t) {}  // en el juego siempre es la misma imagen que se dibuja
int32_t n_Vita_Motor_LetraCarga(Obj *r) { return letraCarga(texto_de(r)); }
int32_t n_Vita_Motor_LetraAlto(int32_t f) { return letraAlto(f); }
float n_Vita_Motor_LetraMide(int32_t f, Obj *s, int32_t alto, uint8_t y) { Cad *c = (Cad *)s; float m[2]; letraMide(f, c->c, c->n, alto, m); return m[y]; }
void n_Vita_Motor_LetraPinta(int32_t l, int32_t f, Obj *s, int32_t alto, float x, float y, uint32_t c, float giro, float ox, float oy, float ex, float ey) { Cad *t = (Cad *)s; letraPinta(l, f, t->c, t->n, alto, x, y, c, giro, ox, oy, ex, ey); }

// ---- sonido ----
void n_Vita_Motor_SonidoAbre(Obj *) { sonidoAbre(); }
void n_Vita_Motor_SonidoBanco(Obj *, Obj *) {}
void n_Vita_Motor_SonidoCuadro() {}  // se hace en EmpiezaCuadro, tambien en las pantallas donde el juego no lo pide
void n_Vita_Motor_SonidoVariable(Obj *n, float v) { variableGlobal(texto_de(n), v); }
int32_t n_Vita_Motor_CategoriaDe(Obj *n) { return categoriaDe(texto_de(n)); }
void n_Vita_Motor_Categoria(int32_t c, int32_t que, float v) { categoria(c, que, v); }
int32_t n_Vita_Motor_CueNuevo(Obj *n) { return avisoNuevo(texto_de(n)); }
void n_Vita_Motor_CueSuelta(int32_t c) { avisoSuelta(c); }
int32_t n_Vita_Motor_CueEstado(int32_t c) { return avisoEstado(c); }
void n_Vita_Motor_CueToca(int32_t c) { avisoToca(c); }
void n_Vita_Motor_CuePara(int32_t c, uint8_t ya) { avisoPara(c, ya); }
void n_Vita_Motor_CueVariable(int32_t c, Obj *n, float v) { avisoVariable(c, texto_de(n), v); }
void n_Vita_Motor_Cue3D(int32_t c, float ex, float ey, float ez, float ox, float oy, float oz) { avisoSitio(c, ex, ey, ez, ox, oy, oz); }

// ---- videos: pendiente ----
int32_t n_Vita_Motor_VideoCarga(Obj *) { return 1; }
void n_Vita_Motor_VideoToca(int32_t) {}
int32_t n_Vita_Motor_VideoTextura(int32_t) {
    static int t = 0;
    if (!t) { uint32_t p[4] = {0xff000000, 0xff000000, 0xff000000, 0xff000000}; t = texNueva(2, 2, false, true); texPon(t, 0, 0, 2, 2, p); }
    return t;
}
