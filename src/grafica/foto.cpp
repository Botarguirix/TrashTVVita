// Guarda una foto en PNG (sin librerias aparte de zlib).
#include "grafica/foto.h"

#include <zlib.h>

#include <cstdio>
#include <cstring>

bool guardaPng(const char *r, const uint8_t *p, int w, int h) {
    std::vector<uint8_t> c; c.reserve((size_t)(w * 3 + 1) * h);
    for (int y = 0; y < h; y++) { c.push_back(0); for (int x = 0; x < w; x++) { const uint8_t *q = p + ((size_t)y * w + x) * 4; c.insert(c.end(), q, q + 3); } }
    uLongf n = compressBound(c.size()); std::vector<uint8_t> z(n); if (compress2(z.data(), &n, c.data(), c.size(), 3) != Z_OK) return false;
    FILE *f = fopen(r, "wb"); if (!f) return false;
    auto g = [](uint8_t *d, uint32_t v) { d[0] = (uint8_t)(v >> 24); d[1] = (uint8_t)(v >> 16); d[2] = (uint8_t)(v >> 8); d[3] = (uint8_t)v; };
    auto trozo = [&](const char *t, const uint8_t *d, uint32_t k) {
        uint8_t b[8]; g(b, k); memcpy(b + 4, t, 4); fwrite(b, 1, 8, f); if (k) fwrite(d, 1, k, f);
        uLong q = crc32(0, b + 4, 4); if (k) q = crc32(q, d, k);
        g(b, (uint32_t)q); fwrite(b, 1, 4, f);
    };
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); uint8_t i[13] = {}; g(i, w); g(i + 4, h); i[8] = 8; i[9] = 2;
    trozo("IHDR", i, 13); trozo("IDAT", z.data(), (uint32_t)n); trozo("IEND", nullptr, 0);
    return !fclose(f);
}
