"""Traduce los efectos de pantalla del juego (D3D9, ps_2_0) a GLSL y sus precalculos a C++.

Uso: efectos.py <carpeta shaders del juego> <salida.cpp>
La salida deriva del juego: solo va a build/, nunca al repositorio.
"""
import glob
import os
import struct
import sys

BIN = {2: '+', 3: '-', 5: '*'}
FPRE = {0x100: '{0}', 0x101: '-{0}', 0x103: '1.0 / {0}', 0x104: '({0}) - floor({0})', 0x108: 'sin({0})', 0x109: 'cos({0})', 0x200: 'std::min({0}, {1})', 0x201: 'std::max({0}, {1})',
        0x202: '{0} < {1} ? 1.0 : 0.0', 0x203: '{0} >= {1} ? 1.0 : 0.0', 0x204: '{0} + {1}', 0x205: '{0} * {1}', 0x208: '{0} / {1}', 0x300: '{0} >= 0 ? {1} : {2}'}


def u32(b, p):
    return struct.unpack_from('<I', b, p)[0]


def cad(b, p):
    return b[p:b.index(b'\0', p)].decode('latin1')


def flo(x):
    s = repr(float(x))
    return s if '.' in s or 'e' in s else s + '.0'


def ctab(b, o):
    """[(nombre, clase de registro, primero, cuantos)]"""
    n, ci = struct.unpack_from('<II', b, o + 12)
    r = []
    for k in range(n):
        nm, rs, ri, rc = struct.unpack_from('<IHHH', b, o + ci + 20 * k)
        r.append((cad(b, o + nm), rs, ri, rc))
    return r


def parametros(b):
    s = b.index(struct.pack('<I', 0xfeff0901))
    base = s + 8
    o = base + u32(b, s + 4)
    np = u32(b, o)
    o += 16
    r = []
    for _ in range(np):
        t, v, _, na = struct.unpack_from('<4I', b, o)
        o += 16 + 8 * na
        t += base
        ty, cl, nm = struct.unpack_from('<3I', b, t)
        n = cad(b, base + nm + 4)
        if cl < 4:
            k = max(1, u32(b, t + 16)) * max(1, u32(b, t + 20)) * max(1, u32(b, t + 24))
            r.append((n, k, [float(x) for x in struct.unpack_from('<%d%s' % (k, 'f' if ty == 3 else 'i'), b, base + v)], max(1, u32(b, t + 16))))
        elif ty == 5:
            r.append((n, 0, [], 1))
    return r


def precalculo(b, i, pars):
    """Cuerpo C++ que rellena las constantes c a partir de los parametros p."""
    tam = (u32(b, i - 4) >> 16) * 4
    q, tabla, lit, L = i + 8, [], (), []
    pos = {n: k for k, (n, *_) in enumerate(pars)}
    while q < i + tam:
        w = u32(b, q)
        if w & 0xffff != 0xfffe:
            break
        tag, d = b[q + 4:q + 8], q + 8
        if tag == b'CTAB':
            tabla = ctab(b, d)
        elif tag == b'CLIT':
            lit = struct.unpack_from('<%dd' % u32(b, d), b, d + 4)
        elif tag == b'FXLC':
            n, z = u32(b, d), d + 4
            for _ in range(n):
                w, na = u32(b, z), u32(b, z + 4)
                z += 8
                arg = []
                for _ in range(na + 1):
                    if u32(b, z):
                        raise ValueError('precalculo con indices')
                    arg.append((u32(b, z + 4), u32(b, z + 8)))
                    z += 12

                def val(a, j):
                    t, of = a[0], a[1] + j
                    if t == 1:
                        return flo(lit[of])
                    if t == 2:
                        for nm, rs, ri, rc in tabla:
                            if ri <= of // 4 < ri + rc:
                                return 'p[%d][%d]' % (pos[nm], (of // 4 - ri) * 4 + of % 4)
                    return {4: 'c', 7: 't'}[t] + '[%d][%d]' % (of // 4, of % 4)
                f = FPRE[w >> 20 & 0x7ff]
                esc = w >> 31
                L.append('{ double x[4]; %s %s }' % (
                    ' '.join('x[%d] = %s;' % (j, f.format(*(val(a, 0 if esc and k == 0 else j) for k, a in enumerate(arg[:-1])))) for j in range(w & 0xffff)),
                    ' '.join('%s = x[%d];' % (val(arg[-1], j), j) for j in range(w & 0xffff))))
        q += 4 + (w >> 16) * 4
    return L


def codigo(b, i):
    """(lineas GLSL, constantes usadas, muestreadores, tabla de constantes)"""
    q, L, defs, usa, mue, tabla, regs = i + 4, [], {}, set(), set(), [], set()

    def fuente(t, comps, tex=False):
        n, k = t & 0x7ff, (t >> 28 & 7) | (t >> 8 & 0x18)
        s = {0: 'r', 2: 'c', 3: 't'}[k] + str(n)
        if k == 2 and n not in defs:
            usa.add(n)
        if k == 0:
            regs.add(n)
        sw = t >> 16 & 255
        w = ''.join('xyzw'[sw >> 2 * c & 3] for c in comps)
        s += '.' + w
        m = t >> 24 & 15
        if m not in (0, 1):
            raise ValueError('modificador %d' % m)
        return '-' + s if m else s
    while True:
        t = u32(b, q)
        op = t & 0xffff
        if t == 0xffff:
            break
        if op == 0xfffe:
            if b[q + 4:q + 8] == b'CTAB':
                tabla = ctab(b, q + 8)
            q += 4 + 4 * (t >> 16 & 0x7fff)
            continue
        n = t >> 24 & 15
        a = struct.unpack_from('<%dI' % n, b, q + 4)
        q += 4 + 4 * n
        if op == 0x51:
            defs[a[0] & 0x7ff] = struct.unpack('<4f', struct.pack('<4I', *a[1:]))
            continue
        if op == 0x1f:
            continue
        ms = a[0] >> 16 & 15
        comps = [c for c in range(4) if ms >> c & 1]
        m = '.' + ''.join('xyzw'[c] for c in comps)
        k = (a[0] >> 28 & 7) | (a[0] >> 8 & 0x18)
        d = 'sal' if k == 8 else 'r%d' % (a[0] & 0x7ff)
        if k == 0:
            regs.add(a[0] & 0x7ff)
        sat = a[0] >> 20 & 1
        tipo = 'float' if len(comps) == 1 else 'vec%d' % len(comps)
        if op == 0x42:
            s = a[2] & 0x7ff
            mue.add(s)
            e = 'texture2D(s%d, %s)' % (s, fuente(a[1], (0, 1)))
            m = ''
        elif op == 1:
            e = fuente(a[1], comps)
        elif op in BIN:
            e = '%s %s %s' % (fuente(a[1], comps), BIN[op], fuente(a[2], comps).replace('-', '(-1.0) * ') if BIN[op] == '*' else '(%s)' % fuente(a[2], comps))
        elif op == 4:
            e = '(%s) * (%s) + (%s)' % tuple(fuente(x, comps) for x in a[1:4])
        elif op == 6:
            e = '%s(1.0 / (%s))' % (tipo, fuente(a[1], comps[:1]))
        elif op == 0x13:
            e = 'fract(%s)' % fuente(a[1], comps)
        elif op == 0x25:
            f = fuente(a[1], (0,))
            if comps != [0]:
                raise ValueError('sincos')
            e = 'cos(%s)' % f
        elif op == 0x58:
            for c in comps:
                L.append('z.%s = (%s) >= 0.0 ? (%s) : (%s);' % (('xyzw'[c],) + tuple(fuente(x, (c,)) for x in a[1:4])))
            e = 'z' + m
        else:
            raise ValueError('instruccion %x' % op)
        L.append('%s%s = %s;' % (d, m, 'clamp(%s, 0.0, 1.0)' % e if sat else e))
    cab = ['uniform sampler2D s%d;' % s for s in sorted(mue)] + ['uniform vec4 c%d;' % c for c in sorted(usa)] + ['varying vec2 vUv;', 'varying vec4 vCol;', 'void main() {', 'vec4 t0 = vec4(vUv, 0.0, 1.0);', 'vec4 z = vec4(0.0);', 'vec4 sal;']
    cab += ['vec4 r%d = vec4(0.0);' % r for r in sorted(regs)] + ['vec4 c%d = vec4(%s);' % (c, ', '.join(map(flo, v))) for c, v in sorted(defs.items())]
    return cab + L + ['gl_FragColor = sal;', '}'], usa, mue, tabla


def main():
    car, sal = sys.argv[1:3]
    G = ['// Generado por tools/efectos.py a partir de los archivos del juego: no se publica.', '#include "grafica/efectos.h"', '#include <algorithm>', '#include <cmath>', 'using std::floor; using std::sin; using std::cos;']
    F = []
    for r in sorted(glob.glob(os.path.join(car, '*.xnb'))):
        n = os.path.splitext(os.path.basename(r))[0]
        b = open(r, 'rb').read()
        pars = parametros(b)
        v = [i for i in range(0, len(b) - 4) if u32(b, i) == 0xffff0200]
        v = [i for i in v if b[i + 8:i + 12] in (b'CTAB', b'PRES') or u32(b, i + 4) & 0xffff == 0xfffe]
        if len(v) != 1:
            raise ValueError('%s: %d programas' % (n, len(v)))
        L, usa, mue, tabla = codigo(b, v[0])
        i = b.find(b'PRES')
        P = precalculo(b, i, pars) if i > 0 else []
        for k, (pn, c, d, el) in enumerate(pars):
            if c:
                G.append('static const float D_%s_%d[] = {%s};' % (n, k, ', '.join(flo(x) + 'f' for x in d)))
        G.append('static const ParamDef P_%s[] = {%s};' % (n, ', '.join('{"%s", %d, %d, %s}' % (pn, c, el, 'D_%s_%d' % (n, k) if c else '0') for k, (pn, c, d, el) in enumerate(pars))))
        C = []
        pos = {x[0]: k for k, x in enumerate(pars)}
        for nm, rs, ri, rc in tabla:
            if rs != 3:   # 3: muestreador
                k = pos[nm]
                paso = pars[k][1] // pars[k][3]   # numeros por elemento
                for e in range(rc):
                    for j in range(paso):
                        C.append('c[%d][%d] = p[%d][%d];' % (ri + e, j, k, e * paso + j))
        G.append('static void F_%s(const float *const *p, double (*c)[4]) { (void)p; (void)c; double t[8][4]; (void)t; %s }' % (n, ' '.join(C + P)))
        G.append('static const char *const T_%s = %s;' % (n, '\n'.join('"%s\\n"' % x for x in L)))
        F.append('{"%s", T_%s, P_%s, %d, F_%s, 0x%xu, 0x%xu},' % (n, n, n, len(pars), n, sum(1 << c for c in usa), sum(1 << s for s in mue)))
    G.append('extern const EfectoDef efectosJuego[] = {%s {0, 0, 0, 0, 0, 0, 0}};' % '\n'.join(F))
    open(sal, 'w', encoding='utf8', newline='\n').write('\n'.join(G) + '\n')
    print('%d efectos traducidos' % len(F))


if __name__ == '__main__':
    main()
