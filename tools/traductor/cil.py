"""Lector de ensamblados .NET (ECMA-335): tipos, metodos, firmas e instrucciones. Sin dependencias."""
import os
import struct
from functools import lru_cache

PRIM = {1: 'void', 2: 'bool', 3: 'char', 4: 'i1', 5: 'u1', 6: 'i2', 7: 'u2', 8: 'i4', 9: 'u4', 10: 'i8', 11: 'u8',
        12: 'r4', 13: 'r8', 14: 'string', 22: 'typedref', 24: 'i', 25: 'u', 28: 'object'}
NOMBRE_PRIM = {'void': 'Void', 'bool': 'Boolean', 'char': 'Char', 'i1': 'SByte', 'u1': 'Byte', 'i2': 'Int16', 'u2': 'UInt16',
               'i4': 'Int32', 'u4': 'UInt32', 'i8': 'Int64', 'u8': 'UInt64', 'r4': 'Single', 'r8': 'Double', 'string': 'String',
               'typedref': 'TypedReference', 'i': 'IntPtr', 'u': 'UIntPtr', 'object': 'Object'}
PRIM_DE = {'System.' + v: ('v', k) for k, v in NOMBRE_PRIM.items()}

# columnas: 2/4 = entero, S cadena, G guid, B blob, numero de tabla en 'tN', codificadas por nombre
COD = {'TypeDefOrRef': (2, [2, 1, 27]), 'HasConstant': (2, [4, 8, 23]),
       'HasCustomAttribute': (5, [6, 4, 1, 2, 8, 9, 10, 0, 14, 23, 20, 17, 26, 27, 32, 35, 38, 39, 40, 42, 44, 43]),
       'HasFieldMarshall': (1, [4, 8]), 'HasDeclSecurity': (2, [2, 6, 32]), 'MemberRefParent': (3, [2, 1, 26, 6, 27]),
       'HasSemantics': (1, [20, 23]), 'MethodDefOrRef': (1, [6, 10]), 'MemberForwarded': (1, [4, 6]),
       'Implementation': (2, [38, 35, 39]), 'CustomAttributeType': (3, [None, None, 6, 10, None]),
       'ResolutionScope': (2, [0, 26, 35, 1]), 'TypeOrMethodDef': (1, [2, 6])}
TABLAS = {0: '2 S G G G', 1: 'ResolutionScope S S', 2: '4 S S TypeDefOrRef t4 t6', 3: 't4', 4: '2 S B', 5: 't6', 6: '4 2 2 S B t8',
          7: 't8', 8: '2 2 S', 9: 't2 TypeDefOrRef', 10: 'MemberRefParent S B', 11: '2 HasConstant B',
          12: 'HasCustomAttribute CustomAttributeType B', 13: 'HasFieldMarshall B', 14: '2 HasDeclSecurity B', 15: '2 4 t2',
          16: '4 t4', 17: 'B', 18: 't2 t20', 19: 't20', 20: '2 S TypeDefOrRef', 21: 't2 t23', 22: 't23', 23: '2 S B',
          24: '2 t6 HasSemantics', 25: 't2 MethodDefOrRef MethodDefOrRef', 26: 'S', 27: 'B', 28: '2 MemberForwarded S t26',
          29: '4 t4', 30: '4 4', 31: '4', 32: '4 2 2 2 2 4 B S S', 33: '4', 34: '4 4 4', 35: '2 2 2 2 4 B S S B', 36: '4 t35',
          37: '4 4 4 t35', 38: '4 S B', 39: '4 4 S S Implementation', 40: '4 4 S Implementation', 41: 't2 t2',
          42: '2 2 TypeOrMethodDef S', 43: 'MethodDefOrRef B', 44: 't42 TypeDefOrRef'}


class Tipo:
    __slots__ = ('asm', 'fila', 'ns', 'nombre', 'flags', '_padre', 'campos', 'metodos', 'dentro', 'ngen', 'pack', 'tam', '_itf', '_impl', 'anidados', '_vt')

    def __repr__(self):
        return self.completo

    @property
    def completo(self):
        if self.dentro:
            return self.dentro.completo + '/' + self.nombre
        return self.ns + '.' + self.nombre if self.ns else self.nombre

    @property
    def padre(self):
        if self._padre is False:
            c = self.asm.tab(2, self.fila)[3]
            self._padre = self.asm.tipo_cod(c) if c[1] else None
        return self._padre

    @property
    def interfaces(self):
        if self._itf is None:
            self._itf = [self.asm.tipo_cod(c) for c in self.asm.itf_de.get(self.fila, [])]
        return self._itf

    @property
    def impls(self):
        if self._impl is None:
            self._impl = [(self.asm.metodo_cod(a), self.asm.metodo_cod(b)) for a, b in self.asm.impl_de.get(self.fila, [])]
        return self._impl

    @property
    def es_interfaz(self):
        return bool(self.flags & 0x20)

    @property
    def abstracto(self):
        return bool(self.flags & 0x80)

    @property
    def es_enum(self):
        p = self.padre
        return bool(p and p[0] == 'c' and p[1].completo == 'System.Enum')

    @property
    def es_valor(self):
        if self._vt is None:
            p = self.padre
            n = p[1].completo if p and p[0] == 'c' else ''
            self._vt = n == 'System.Enum' or (n == 'System.ValueType' and self.completo != 'System.Enum')
        return self._vt


class Campo:
    __slots__ = ('tipo', 'fila', 'nombre', 'flags', 'sig')

    @property
    def estatico(self):
        return bool(self.flags & 0x10)

    @property
    def literal(self):
        return bool(self.flags & 0x40)

    def __repr__(self):
        return '%s::%s' % (self.tipo, self.nombre)


class Metodo:
    __slots__ = ('tipo', 'fila', 'nombre', 'flags', 'impl', 'rva', 'con_this', 'ret', 'pars', 'ngen', '_cuerpo')

    @property
    def estatico(self):
        return bool(self.flags & 0x10)

    @property
    def virtual(self):
        return bool(self.flags & 0x40)

    @property
    def nuevo(self):
        return bool(self.flags & 0x100)

    @property
    def abstracto(self):
        return bool(self.flags & 0x400)

    @property
    def publico(self):
        return self.flags & 7 == 6

    @property
    def interno(self):  # sin IL: InternalCall, PInvoke o 'runtime'
        return not self.rva

    def __repr__(self):
        return '%s::%s(%s)' % (self.tipo, self.nombre, ','.join(map(texto, self.pars)))


def texto(t):
    k = t[0]
    if k == 'v':
        return t[1]
    if k == 'c':
        return t[1].completo + ('<' + ','.join(map(texto, t[2])) + '>' if t[2] else '')
    if k == 'sz':
        return texto(t[1]) + '[]'
    if k == 'md':
        return texto(t[1]) + '[' + ',' * (t[2] - 1) + ']'
    if k == 'ptr':
        return texto(t[1]) + '*'
    if k == 'ref':
        return texto(t[1]) + '&'
    if k == 'var':
        return '!%d' % t[1]
    if k == 'mvar':
        return '!!%d' % t[1]
    return str(t)


class Universo:
    """Dos librerias: el programa del juego y la nuestra, que hace de .NET, XNA, EasyStorage y Windows.Forms a la vez."""
    def __init__(self, juego, base):
        self.juego, self.base = Ensamblado(self, 'TrashTV', juego), Ensamblado(self, 'mscorlib', base)

    def carga(self, nombre):
        return self.juego if nombre == 'TrashTV' else self.base

    def tipo(self, completo, asm=None):
        for a in ([self.carga(asm)] if asm else [self.base, self.juego]):
            if completo in a.por_nombre:
                return a.por_nombre[completo]
        return None


class Ensamblado:
    def __init__(self, uni, nombre, ruta):
        self.uni, self.nombre = uni, nombre
        b = self.b = open(ruta, 'rb').read()
        pe = struct.unpack_from('<I', b, 60)[0]
        nsec, optn = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]
        opt = pe + 24
        dd = opt + (96 if struct.unpack_from('<H', b, opt)[0] == 0x10b else 112)
        self.secc = [struct.unpack_from('<IIII', b, opt + optn + 40 * i + 8) for i in range(nsec)]
        cli = self.off(struct.unpack_from('<I', b, dd + 14 * 8)[0])
        md = self.off(struct.unpack_from('<I', b, cli + 8)[0])
        p = md + 16 + struct.unpack_from('<I', b, md + 12)[0]
        ns = struct.unpack_from('<H', b, p + 2)[0]
        p += 4
        fl = {}
        for _ in range(ns):
            o, t = struct.unpack_from('<II', b, p)
            p += 8
            q = b.index(b'\0', p)
            n = b[p:q].decode()
            p = p + ((q - p + 4) & ~3)
            fl[n] = (md + o, t)
        self.str0, self.us0, self.blob0 = (fl.get(x, (0, 0))[0] for x in ('#Strings', '#US', '#Blob'))
        self._tablas(fl.get('#~') or fl['#-'])
        self._monta()

    def off(self, rva):
        for vs, va, rs, ro in self.secc:
            if va <= rva < va + max(vs, rs):
                return rva - va + ro
        raise ValueError('rva %x' % rva)

    def _tablas(self, f):
        b, p = self.b, f[0]
        hs = b[p + 6]
        val = struct.unpack_from('<Q', b, p + 8)[0]
        p += 24
        self.n = [0] * 64
        for i in range(64):
            if val >> i & 1:
                self.n[i] = struct.unpack_from('<I', b, p)[0]
                p += 4
        ts, tg, tb = (4 if hs & x else 2 for x in (1, 2, 4))
        self.esq = {}
        for i in range(64):
            if not self.n[i]:
                continue
            cols = []
            o = 0
            for c in TABLAS[i].split():
                if c in '24':
                    k, t = ('n', int(c))
                elif c == 'S':
                    k, t = 'S', ts
                elif c == 'G':
                    k, t = 'n', tg
                elif c == 'B':
                    k, t = 'B', tb
                elif c[0] == 't' and c[1:].isdigit():
                    k, t = 'n', 4 if self.n[int(c[1:])] > 65535 else 2
                else:
                    bits, tt = COD[c]
                    k, t = (bits, tt), 4 if max(self.n[x] for x in tt if x is not None) >= 1 << (16 - bits) else 2
                cols.append((k, o, '<I' if t == 4 else '<H'))
                o += t
            self.esq[i] = (p, o, cols)
            p += o * self.n[i]

    @lru_cache(None)
    def tab(self, t, i):
        base, tam, cols = self.esq[t]
        base += (i - 1) * tam
        r = []
        for k, o, f in cols:
            v = struct.unpack_from(f, self.b, base + o)[0]
            if k == 'S':
                q = self.str0 + v
                v = self.b[q:self.b.index(b'\0', q)].decode('utf8')
            elif isinstance(k, tuple):
                v = (k[1][v & ((1 << k[0]) - 1)], v >> k[0])
            r.append(v)
        return r

    def filas(self, t):
        return ((i, self.tab(t, i)) for i in range(1, self.n[t] + 1))

    def blob(self, i):
        n, p = num(self.b, self.blob0 + i)
        return self.b[p:p + n]

    def _monta(self):
        n = self.n
        self.tipos = [None]
        self.campos, self.metodos = [None] * (n[4] + 1), [None] * (n[6] + 1)
        self.itf_de, self.impl_de = {}, {}
        for i, f in self.filas(2):
            t = Tipo()
            t.asm, t.fila, t.flags, t.nombre, t.ns = self, i, f[0], f[1], f[2]
            t._padre, t._itf, t._impl, t._vt, t.dentro, t.ngen, t.pack, t.tam, t.anidados = False, None, None, None, None, 0, 0, 0, []
            self.tipos.append(t)
        for i, f in self.filas(41):
            t = self.tipos[f[0]]
            t.dentro = self.tipos[f[1]]
            t.dentro.anidados.append(t)
        self.gen_met = {}
        for i, f in self.filas(42):
            if f[2][0] == 2:
                self.tipos[f[2][1]].ngen += 1
            else:
                self.gen_met[f[2][1]] = self.gen_met.get(f[2][1], 0) + 1
        for i, f in self.filas(15):
            self.tipos[f[2]].pack, self.tipos[f[2]].tam = f[0], f[1]
        for i, f in self.filas(9):
            self.itf_de.setdefault(f[0], []).append(f[1])
        for i, f in self.filas(25):
            self.impl_de.setdefault(f[0], []).append((f[1], f[2]))
        for i in range(1, n[2] + 1):
            t, a = self.tipos[i], self.tab(2, i)
            z = self.tab(2, i + 1) if i < n[2] else [0, 0, 0, 0, n[4] + 1, n[6] + 1]
            t.campos, t.metodos = [], []
            for j in range(a[4], z[4]):
                f = self.tab(4, j)
                c = Campo()
                c.tipo, c.fila, c.flags, c.nombre, c.sig = t, j, f[0], f[1], None
                self.campos[j] = c
                t.campos.append(c)
            for j in range(a[5], z[5]):
                f = self.tab(6, j)
                m = Metodo()
                m.tipo, m.fila, m.rva, m.impl, m.flags, m.nombre, m._cuerpo = t, j, f[0], f[1], f[2], f[3], None
                m.ngen = self.gen_met.get(j, 0)
                m.ret = m.pars = None
                self.metodos[j] = m
                t.metodos.append(m)
        self.por_nombre = {t.completo: t for t in self.tipos[1:]}
        self.exportados = {}
        for i, f in self.filas(39):
            if f[4][0] == 35:
                self.exportados[f[3] + '.' + f[2] if f[3] else f[2]] = self.tab(35, f[4][1])[6]
        self.offsets = {f[1]: f[0] for i, f in self.filas(16)}
        self.rvas = {f[1]: f[0] for i, f in self.filas(29)}
        self.consts = {}
        for i, f in self.filas(11):
            if f[1][0] == 4:
                self.consts[f[1][1]] = (f[0] & 255, self.blob(f[2]))
        self._atr = None

    def firma(self, m):
        """Completa la firma de un metodo (perezoso: hay miles)."""
        if m.pars is None:
            _, m.con_this, m.ret, m.pars = self.sig_metodo(self.blob(self.tab(6, m.fila)[4]))
        return m

    def tipo_campo(self, c):
        if c.sig is None:
            c.sig = self.sig_tipo(self.blob(self.tab(4, c.fila)[2]), 1)[0]
        return c.sig

    def atributos(self, tabla, fila):
        """Nombres de los atributos puestos a un elemento."""
        if self._atr is None:
            self._atr = {}
            for i, f in self.filas(12):
                self._atr.setdefault(f[0], []).append(i)
        r = []
        for i in self._atr.get((tabla, fila), []):
            f = self.tab(12, i)
            if f[1][0] == 6:
                r.append((self.metodos[f[1][1]].tipo.completo, f[2]))
            else:
                pt = self.tab(10, f[1][1])[0]
                if pt[0] == 1:
                    x = self.tab(1, pt[1])
                    r.append((x[2] + '.' + x[1] if x[2] else x[1], f[2]))
                elif pt[0] == 2:
                    r.append((self.tipos[pt[1]].completo, f[2]))
        return r

    # --- referencias ---
    @lru_cache(None)
    def ref_tipo(self, i):
        amb, n, ns = self.tab(1, i)
        if amb[0] == 1:
            p = self.ref_tipo(amb[1])
            for x in p.anidados:
                if x.nombre == n:
                    return x
            raise KeyError(n)
        c = ns + '.' + n if ns else n
        if amb[0] != 35:
            return self.por_nombre[c]
        return self.busca_en(self.tab(35, amb[1])[6], c)

    def busca_en(self, asm, c):
        for _ in range(8):
            a = self.uni.carga(asm)
            if not a:
                break
            if c in a.por_nombre:
                return a.por_nombre[c]
            if c not in a.exportados:
                break
            asm = a.exportados[c]
        raise KeyError('tipo %s en %s' % (c, asm))

    def tipo_cod(self, c):
        t, i = c
        if t == 2:
            return simple(self.tipos[i])
        if t == 1:
            return simple(self.ref_tipo(i))
        return self.sig_tipo(self.blob(self.tab(27, i)[0]), 0)[0]

    def tipo_token(self, tk):
        return self.tipo_cod((tk >> 24, tk & 0xffffff))

    @lru_cache(None)
    def metodo_cod(self, c):
        """(tipo contenedor con argumentos, Metodo, argumentos de metodo)"""
        t, i = c
        if t == 43:
            f = self.tab(43, i)
            p, m, _ = self.metodo_cod(f[0])
            b = self.blob(f[1])
            n, q = num(b, 1)
            r = []
            for _ in range(n):
                x, q = self.sig_tipo(b, q)
                r.append(x)
            return p, m, tuple(r)
        if t == 6:
            m = self.metodos[i]
            m.tipo.asm.firma(m)
            return simple(m.tipo), m, ()
        par, nom, sg = self.tab(10, i)
        if par[0] == 6:
            return self.metodo_cod(par)
        p = self.tipo_cod(par)
        ng, ct, ret, pars = self.sig_metodo(self.blob(sg))
        if p[0] in ('md', 'sz'):
            return p, (nom, ret, pars), ()
        d = def_de(self.uni, p)
        while d:
            for m in d.metodos:
                if m.nombre == nom and m.ngen == ng:
                    d.asm.firma(m)
                    if len(m.pars) == len(pars) and m.pars == pars and m.ret == ret:
                        return p, m, ()
            q = d.padre
            if not q:
                break
            if q[0] == 'c' and q[2]:
                q = sustituye(q, p[2] if p[0] == 'c' else (), ())
            p, d = q, def_de(self.uni, q)
        raise KeyError('metodo %s::%s' % (texto(self.tipo_cod(par)), nom))

    @lru_cache(None)
    def campo_token(self, tk):
        t, i = tk >> 24, tk & 0xffffff
        if t == 4:
            c = self.campos[i]
            return simple(c.tipo), c
        par, nom, sg = self.tab(10, i)
        p = self.tipo_cod(par)
        d = def_de(self.uni, p)
        while d:
            for c in d.campos:
                if c.nombre == nom:
                    return p, c
            p = sustituye(d.padre, p[2] if p[0] == 'c' else (), ()) if d.padre else None
            d = def_de(self.uni, p) if p else None
        raise KeyError('campo ' + nom)

    def cadena_us(self, i):
        n, p = num(self.b, self.us0 + i)
        return struct.unpack_from('<%dH' % (n // 2), self.b, p)

    # --- firmas ---
    def sig_metodo(self, b):
        cc, p, ng = b[0], 1, 0
        if cc & 0x10:
            ng, p = num(b, p)
        n, p = num(b, p)
        ret, p = self.sig_tipo(b, p)
        r = []
        for _ in range(n):
            t, p = self.sig_tipo(b, p)
            r.append(t)
        return ng, bool(cc & 0x20), ret, tuple(r)

    def sig_tipo(self, b, p):
        e = b[p]
        p += 1
        if e in PRIM:
            return ('v', PRIM[e]), p
        if e in (0x1f, 0x20):
            _, p = num(b, p)
            return self.sig_tipo(b, p)
        if e in (0x45, 0x41):
            return self.sig_tipo(b, p)
        if e == 6:
            return self.sig_tipo(b, p)
        if e in (0x11, 0x12):
            v, p = num(b, p)
            return self.tipo_cod(([2, 1, 27][v & 3], v >> 2)), p
        if e in (0x13, 0x1e):
            v, p = num(b, p)
            return ('var' if e == 0x13 else 'mvar', v), p
        if e in (0x0f, 0x10, 0x1d):
            t, p = self.sig_tipo(b, p)
            return ({0x0f: 'ptr', 0x10: 'ref', 0x1d: 'sz'}[e], t), p
        if e == 0x14:
            t, p = self.sig_tipo(b, p)
            rk, p = num(b, p)
            for _ in range(2):
                n, p = num(b, p)
                for _ in range(n):
                    _, p = num(b, p)
            return ('md', t, rk), p
        if e == 0x15:
            t, p = self.sig_tipo(b, p)
            n, p = num(b, p)
            r = []
            for _ in range(n):
                x, p = self.sig_tipo(b, p)
                r.append(x)
            return ('c', t[1], tuple(r)), p
        if e == 0x1b:
            ng, ct, ret, pars = self.sig_metodo(b[p:])
            return ('fn',), len(b)
        raise ValueError('firma %x' % e)

    def cuerpo(self, m):
        if m._cuerpo is None:
            m._cuerpo = self._cuerpo(m)
        return m._cuerpo

    def _cuerpo(self, m):
        b, p = self.b, self.off(m.rva)
        eh = []
        if b[p] & 3 == 2:
            return b[p + 1:p + 1 + (b[p] >> 2)], [], eh
        fl, _, tam, lv = struct.unpack_from('<HHII', b, p)
        il = b[p + 12:p + 12 + tam]
        loc = []
        if lv:
            s = self.blob(self.tab(17, lv & 0xffffff)[0])
            n, q = num(s, 1)
            for _ in range(n):
                t, q = self.sig_tipo(s, q)
                loc.append(t)
        if fl & 8:
            q = (p + 12 + tam + 3) & ~3
            while True:
                k = b[q]
                if k & 0x40:
                    n = (struct.unpack_from('<I', b, q)[0] >> 8) // 24
                    cl = [struct.unpack_from('<IIIIII', b, q + 4 + 24 * i) for i in range(n)]
                    q += 4 + 24 * n
                else:
                    n = b[q + 1] // 12
                    cl = [struct.unpack_from('<HHBHBI', b, q + 4 + 12 * i) for i in range(n)]
                    q += 4 + 12 * n
                eh += cl
                if not k & 0x80:
                    break
                q = (q + 3) & ~3
        return il, loc, eh


def num(b, p):
    x = b[p]
    if x < 0x80:
        return x, p + 1
    if x < 0xc0:
        return (x & 0x3f) << 8 | b[p + 1], p + 2
    return (x & 0x1f) << 24 | b[p + 1] << 16 | b[p + 2] << 8 | b[p + 3], p + 4


def simple(t):
    """Tipo sin instanciar; los generados por el nucleo se escriben como primitivos."""
    if t.asm.nombre == 'mscorlib' and t.completo in PRIM_DE:
        return PRIM_DE[t.completo]
    return ('c', t, tuple(('var', i) for i in range(t.ngen)))


def def_de(uni, t):
    if t[0] == 'c':
        return t[1]
    if t[0] == 'v':
        return uni.tipo('System.' + NOMBRE_PRIM[t[1]], 'mscorlib')
    if t[0] in ('sz', 'md'):
        return uni.tipo('System.Array', 'mscorlib')
    return None


@lru_cache(None)
def sustituye(t, ta, ma):
    k = t[0]
    if k == 'v' or k == 'fn':
        return t
    if k == 'var':
        return ta[t[1]] if t[1] < len(ta) else t
    if k == 'mvar':
        return ma[t[1]] if t[1] < len(ma) else t
    if k == 'c':
        return ('c', t[1], tuple(sustituye(x, ta, ma) for x in t[2])) if t[2] else t
    if k == 'md':
        return (k, sustituye(t[1], ta, ma), t[2])
    return (k, sustituye(t[1], ta, ma))


OPS = {}


def _ops():
    nada = '''nop break ldarg.0 ldarg.1 ldarg.2 ldarg.3 ldloc.0 ldloc.1 ldloc.2 ldloc.3 stloc.0 stloc.1 stloc.2 stloc.3
    ldarg.s:1 ldarga.s:1 starg.s:1 ldloc.s:1 ldloca.s:1 stloc.s:1 ldnull ldc.i4.m1 ldc.i4.0 ldc.i4.1 ldc.i4.2 ldc.i4.3 ldc.i4.4 ldc.i4.5
    ldc.i4.6 ldc.i4.7 ldc.i4.8 ldc.i4.s:b ldc.i4:i ldc.i8:q ldc.r4:f ldc.r8:d ? dup pop jmp:T call:T calli:T ret br.s:r brfalse.s:r
    brtrue.s:r beq.s:r bge.s:r bgt.s:r ble.s:r blt.s:r bne.un.s:r bge.un.s:r bgt.un.s:r ble.un.s:r blt.un.s:r br:R brfalse:R brtrue:R
    beq:R bge:R bgt:R ble:R blt:R bne.un:R bge.un:R bgt.un:R ble.un:R blt.un:R switch:S ldind.i1 ldind.u1 ldind.i2 ldind.u2 ldind.i4
    ldind.u4 ldind.i8 ldind.i ldind.r4 ldind.r8 ldind.ref stind.ref stind.i1 stind.i2 stind.i4 stind.i8 stind.r4 stind.r8 add sub mul
    div div.un rem rem.un and or xor shl shr shr.un neg not conv.i1 conv.i2 conv.i4 conv.i8 conv.r4 conv.r8 conv.u4 conv.u8 callvirt:T
    cpobj:T ldobj:T ldstr:T newobj:T castclass:T isinst:T conv.r.un ? ? unbox:T throw ldfld:T ldflda:T stfld:T ldsfld:T ldsflda:T
    stsfld:T stobj:T conv.ovf.i1.un conv.ovf.i2.un conv.ovf.i4.un conv.ovf.i8.un conv.ovf.u1.un conv.ovf.u2.un conv.ovf.u4.un
    conv.ovf.u8.un conv.ovf.i.un conv.ovf.u.un box:T newarr:T ldlen ldelema:T ldelem.i1 ldelem.u1 ldelem.i2 ldelem.u2 ldelem.i4
    ldelem.u4 ldelem.i8 ldelem.i ldelem.r4 ldelem.r8 ldelem.ref stelem.i stelem.i1 stelem.i2 stelem.i4 stelem.i8 stelem.r4 stelem.r8
    stelem.ref ldelem:T stelem:T unbox.any:T'''.split()
    for i, x in enumerate(nada):
        if x != '?':
            n, _, a = x.partition(':')
            OPS[i] = (n, a)
    for i, x in zip(range(0xb3, 0xbb), 'conv.ovf.i1 conv.ovf.u1 conv.ovf.i2 conv.ovf.u2 conv.ovf.i4 conv.ovf.u4 conv.ovf.i8 conv.ovf.u8'.split()):
        OPS[i] = (x, '')
    for i, x in {0xc2: 'refanyval:T', 0xc3: 'ckfinite', 0xc6: 'mkrefany:T', 0xd0: 'ldtoken:T', 0xd1: 'conv.u2', 0xd2: 'conv.u1', 0xd3: 'conv.i',
                 0xd4: 'conv.ovf.i', 0xd5: 'conv.ovf.u', 0xd6: 'add.ovf', 0xd7: 'add.ovf.un', 0xd8: 'mul.ovf', 0xd9: 'mul.ovf.un', 0xda: 'sub.ovf',
                 0xdb: 'sub.ovf.un', 0xdc: 'endfinally', 0xdd: 'leave:R', 0xde: 'leave.s:r', 0xdf: 'stind.i', 0xe0: 'conv.u'}.items():
        n, _, a = x.partition(':')
        OPS[i] = (n, a)
    for i, x in enumerate('''arglist ceq cgt cgt.un clt clt.un ldftn:T ldvirtftn:T ? ldarg:2 ldarga:2 starg:2 ldloc:2 ldloca:2 stloc:2 localloc ?
    endfilter unaligned.:1 volatile. tail. initobj:T constrained.:T cpblk initblk no.:1 rethrow ? sizeof:T refanytype readonly.'''.split()):
        if x != '?':
            n, _, a = x.partition(':')
            OPS[0xfe00 + i] = (n, a)


_ops()
FMT = {'1': '<B', '2': '<H', 'b': '<b', 'i': '<i', 'q': '<q', 'f': '<f', 'd': '<d', 'T': '<I', 'r': '<b', 'R': '<i'}


def instrucciones(il):
    """[(posicion, nombre, operando, siguiente)]; los saltos ya vienen como posicion absoluta."""
    r, p, n = [], 0, len(il)
    while p < n:
        o, c = p, il[p]
        p += 1
        if c == 0xfe:
            c = 0xfe00 | il[p]
            p += 1
        nom, a = OPS[c]
        v = None
        if a == 'S':
            k = struct.unpack_from('<I', il, p)[0]
            d = struct.unpack_from('<%di' % k, il, p + 4)
            p += 4 + 4 * k
            v = [p + x for x in d]
        elif a:
            v = struct.unpack_from(FMT[a], il, p)[0]
            p += struct.calcsize(FMT[a])
            if a in 'rR':
                v += p
        r.append((o, nom, v, p))
    return r
