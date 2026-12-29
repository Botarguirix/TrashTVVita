// Dibujo comun a PC y Vita. Las medidas son las del juego (1024x768 por imagen); por dentro se pinta a la escala de la pantalla.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct PintaCuenta { int tandas, cuadros, lienzos, efectos, subidas; };
extern PintaCuenta pintaCuenta;
struct CargaImagenes { int n; int32_t lee, crea; }; extern CargaImagenes cargaImagenes;  // microsegundos
void pintaInicia(int ancho, int alto);  // tamano real de la pantalla; OpenGL ya debe estar en marcha
void pintaEmpieza();
void pintaAcaba();
void pintaFoto(std::vector<uint8_t> &rgba);  // lo que hay en pantalla, de arriba abajo
double pintaBytes();                    // memoria de imagenes y lienzos, en MiB
void pantallaMide(int w, int h);

int texCarga(const std::string &r);
int texNueva(int w, int h, bool lienzo, bool conserva);
void texSuelta(int t);
int texMide(int t, bool alto);
void texLee(int t, int x, int y, int w, int h, uint32_t *d);
void texPon(int t, int x, int y, int w, int h, const uint32_t *d);
void lienzo(int t);
void limpiaLienzo(uint32_t c);
void unidad(int i, int t);
void muestreo(int i, int m);

int loteNuevo();
void loteSuelta(int l);
void loteEmpieza(int l);
void loteCuadro(int l, int t, float x, float y, float w, float h, float sx, float sy, float sw, float sh, uint32_t c, float giro, float ox, float oy, int fx);
void loteAcaba(int l, int mezcla, int muestra, int plantilla, int refer, int efecto);

int efectoNuevo(const std::string &n);
void efectoSuelta(int e);
int efectoParam(int e, const std::string &n);
void efectoPon(int e, int p, int i, const float *v, int n);

int letraCarga(const std::string &r);
// De donde salen los dibujos de otra letra. Unidades propias, con la y hacia arriba desde la linea base.
struct Dibujante {
    virtual bool caja(uint16_t c, float b[4]) = 0;   // izquierda, abajo, derecha, arriba; false: no tiene el signo
    virtual bool dibuja(uint16_t c, float ex, float ey, std::vector<uint8_t> &a, int &w, int &h) = 0;  // 8 bits; ex, ey: puntos por unidad
    virtual ~Dibujante() {}
};
void pintaFuente(const std::vector<uint8_t> &ttf);  // vacio: la del juego
void pintaFuente(Dibujante *d);
int letraAlto(int f);
void letraMide(int f, const uint16_t *s, int n, int alto, float *m);
void letraPinta(int l, int f, const uint16_t *s, int n, int alto, float x, float y, uint32_t c, float giro, float ox, float oy, float ex, float ey);
void pintaVuelca(const std::string &dir);   // pruebas: cada lienzo a PNG; vacio: parar
extern int pruebaVariantes; void pintaMide(int cuadros, double (*ms)());   // pruebas: tiempo de la grafica por lienzo
