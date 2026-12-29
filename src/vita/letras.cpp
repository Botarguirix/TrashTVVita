// Las letras de la propia Vita (menu MODS), con la biblioteca de fuentes del sistema.
#include <cstdlib>
#include <cstring>
#include <psp2/pvf.h>
#include <psp2/sysmodule.h>

#include "grafica/pinta.h"
#include "rt/plataforma.h"

namespace {
ScePvfPointer pide(ScePvfPointer, ScePvfU32 n) { return malloc(n); }
ScePvfPointer cambia(ScePvfPointer, ScePvfPointer p, ScePvfU32 n) { return realloc(p, n); }
void suelta(ScePvfPointer, ScePvfPointer p) { free(p); }
constexpr float kRef = 64;   // tamano al que se miden los signos

struct Sistema : Dibujante {
    ScePvfFontId f = nullptr;
    bool mide(uint16_t c, float ex, float ey, ScePvfCharInfo &i) {
        memset(&i, 0, sizeof i);
        return scePvfIsElement(f, c) && scePvfSetCharSize(f, kRef * ex, kRef * ey) >= 0 && scePvfGetCharInfo(f, c, &i) >= 0;
    }
    // La Vita da las medidas en glyphMetrics (en 64 avos de punto); bitmapWidth y compania llegan a cero.
    bool caja(uint16_t c, float b[4]) override {
        ScePvfCharInfo i; if (!mide(c, 1, 1, i)) return false;
        const ScePvfIGlyphMetricsInfo &g = i.glyphMetrics;
        b[0] = g.horizontalBearingX64 / 64.f; b[2] = b[0] + g.width64 / 64.f; b[3] = g.horizontalBearingY64 / 64.f; b[1] = b[3] - g.height64 / 64.f; return true;
    }
    bool dibuja(uint16_t c, float ex, float ey, std::vector<uint8_t> &a, int &w, int &h) override {
        ScePvfCharInfo i; if (!mide(c, ex, ey, i)) return false;
        const ScePvfIGlyphMetricsInfo &g = i.glyphMetrics;
        w = (int)(g.width64 + 63) / 64; h = (int)(g.height64 + 63) / 64; if (w <= 0 || h <= 0) return false;
        a.assign((size_t)w * h, 0);
        ScePvfUserImageBufferRec r; memset(&r, 0, sizeof r);
        r.pixelFormat = SCE_PVF_USERIMAGE_DIRECT8; r.xPos64 = -g.horizontalBearingX64; r.yPos64 = g.horizontalBearingY64;
        r.rect.width = (ScePvfU16)w; r.rect.height = (ScePvfU16)h; r.bytesPerLine = (ScePvfU16)w; r.buffer = a.data();
        return scePvfGetCharGlyphImage(f, c, &r) >= 0;
    }
};
}

Dibujante *plataformaLetraSistema(int cual) {
    static Sistema s[4]; static ScePvfLibId lib; static bool probado;
    if (!probado) {
        probado = true; sceSysmoduleLoadModule(SCE_SYSMODULE_PGF);
        ScePvfInitRec ini = {nullptr, 4, nullptr, nullptr, pide, cambia, suelta}; ScePvfError e = 0; lib = scePvfNewLib(&ini, &e);
        if (e) { anota("AVISO: sin letras del sistema (0x%08x)", (unsigned)e); lib = nullptr; }
        if (lib) scePvfSetResolution(lib, 72, 72);
        static const int tipo[4][2] = {{SCE_PVF_FAMILY_SANSERIF, SCE_PVF_STYLE_BOLD}, {SCE_PVF_FAMILY_SANSERIF, SCE_PVF_STYLE_REGULAR},
            {SCE_PVF_FAMILY_SANSERIF, SCE_PVF_STYLE_NARROW}, {SCE_PVF_FAMILY_SERIF, SCE_PVF_STYLE_REGULAR}};
        for (int i = 0; lib && i < 4; i++) {
            ScePvfFontStyleInfo q; memset(&q, 0, sizeof q); q.familyCode = (ScePvfU16)tipo[i][0]; q.style = (ScePvfU16)tipo[i][1]; q.languageCode = SCE_PVF_LANGUAGE_LATIN;
            const ScePvfFontIndex n = scePvfFindOptimumFont(lib, &q, &e); if (e) continue;
            s[i].f = scePvfOpen(lib, n, SCE_PVF_FILEBASEDSTREAM, &e); if (e) s[i].f = nullptr;
        }
    }
    return cual >= 0 && cual < 4 && s[cual].f ? &s[cual] : nullptr;
}
