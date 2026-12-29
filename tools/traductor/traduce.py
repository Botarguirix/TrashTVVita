"""Traduce a C++ los metodos .NET del juego alcanzables desde Program.Main.

Uso: traduce.py <TrashTV.exe> <mscorlib.dll propia> <salida> --rt <carpetas con las nativas> [--partes N]
La salida es codigo derivado del juego: solo va a build/ o work/, nunca al repositorio.
"""
import argparse
import collections
import copy
import hashlib
import os
import re
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cil  # noqa: E402
from cil import sustituye, texto  # noqa: E402

CT = {'void': 'void', 'bool': 'uint8_t', 'char': 'uint16_t', 'i1': 'int8_t', 'u1': 'uint8_t', 'i2': 'int16_t', 'u2': 'uint16_t',
      'i4': 'int32_t', 'u4': 'uint32_t', 'i8': 'int64_t', 'u8': 'uint64_t', 'r4': 'float', 'r8': 'double', 'i': 'iptr', 'u': 'iptr'}
KS = {'bool': 'i4', 'char': 'i4', 'i1': 'i4', 'u1': 'i4', 'i2': 'i4', 'u2': 'i4', 'i4': 'i4', 'u4': 'i4', 'i8': 'i8', 'u8': 'i8',
      'r4': 'r4', 'r8': 'r8', 'i': 'p', 'u': 'p', 'string': 'o', 'object': 'o'}
CK = {'i4': 'int32_t', 'i8': 'int64_t', 'r4': 'float', 'r8': 'double', 'p': 'iptr', 'o': 'Obj *'}
OBJ, CAD = ('v', 'object'), ('v', 'string')
FIJOS = {'System.Delegate': [('void *', 'f', 0), ('Obj *', 'obj', 1), ('Obj *', 'lista', 1), ('int32_t', 'est', 0)],
         'System.MulticastDelegate': [], 'System.Type': [('Clase *', 'c', 0)], 'System.Array': [('int32_t', 'n', 0), ('int32_t', 'dims', 0)]}
EXCEPCIONES = ['System.NullReferenceException', 'System.IndexOutOfRangeException', 'System.InvalidCastException', 'System.DivideByZeroException',
               'System.OverflowException', 'System.NotSupportedException', 'System.ArgumentException', 'System.ArgumentOutOfRangeException',
               'System.ArgumentNullException', 'System.InvalidOperationException']


def san(s):
    return re.sub(r'\W', '_', s)


def h6(s):
    return hashlib.md5(s.encode()).hexdigest()[:6]


class NoSoportado(Exception):
    pass


class Traductor:
    def __init__(self, juego, base, rt):
        self.u = cil.Universo(juego, base)
        self.nativas, self.nat_usadas = {}, set()   # nombre: numeros de parametros que admite
        for r, _, fs in (x for y in rt.split(',') for x in os.walk(y)):
            for f in fs:
                if f.endswith('.cpp'):
                    for n, p in re.findall(r'^[\w\s\*]*?\b(n_\w+)\s*\(([^()]*)\)', open(os.path.join(r, f), encoding='utf8').read(), re.M):
                        self.nativas.setdefault(n, set()).add(len(p.split(',')) if p.strip() else 0)
        self.nom_t, self.usados = {}, {}
        self.met, self.cola = {}, collections.deque()  # clave -> (nombre, texto)
        self.inst, self.clases, self.pend_vt = {}, {}, []
        self.vllam = collections.defaultdict(dict)   # clave de tipo -> metodos virtuales llamados
        self.insts_de = collections.defaultdict(list)
        self.structs, self.orden_vt = {}, []
        self.estat = {}
        self.lits, self.lit_l = {}, []
        self.datos, self.dat_l = {}, []
        self.faltan = collections.Counter()   # sin implementacion nativa
        self.errores = {}
        self._c = {}
        self.con_captura = set()

    # ---- nombres y tipos ----
    def T(self, completo, asm=None, args=()):
        t = self.u.tipo(completo, asm)
        if not t:
            raise KeyError(completo)
        r = cil.simple(t)
        return ('c', t, tuple(args)) if args else r

    def d(self, t):
        return cil.def_de(self.u, t)

    def nt(self, t):
        n = self.nom_t.get(t)
        if not n:
            s = texto(t)
            n = san(s).strip('_') if t[0] != 'sz' else san(texto(t[1])).strip('_') + '_arr'
            if t[0] == 'v':
                n = 'System_' + cil.NOMBRE_PRIM[t[1]]
            if len(n) > 90:
                n = n[:80] + h6(s)
            if n in self.usados and self.usados[n] != t:
                n += '_' + h6(s + (t[1].asm.nombre if t[0] == 'c' else ''))
            self.usados[n] = t
            self.nom_t[t] = n
        return n

    def base_enum(self, d):
        for c in d.campos:
            if not c.estatico:
                return d.asm.tipo_campo(c)

    def esval(self, t):
        k = t[0]
        if k == 'v':
            return t[1] not in ('string', 'object')
        return k == 'c' and t[1].es_valor or k in ('ptr', 'ref', 'fn')

    def esenum(self, t):
        return t[0] == 'c' and t[1].es_enum

    def ct(self, t):
        """Tipo C++ para campos, locales y parametros."""
        k = t[0]
        if k == 'v':
            return CT.get(t[1], 'Obj *')
        if k in ('ptr', 'ref', 'fn'):
            return 'iptr'
        if k == 'c' and t[1].es_valor:
            if t[1].es_enum:
                return self.ct(self.base_enum(t[1]))
            self.struct(t)
            return 'V_' + self.nt(t)
        if k in ('var', 'mvar'):
            raise NoSoportado('tipo generico sin resolver ' + texto(t))
        return 'Obj *'

    def ks(self, t):
        k = t[0]
        if k == 'v':
            if t[1] not in KS:
                raise NoSoportado('tipo ' + t[1])
            return KS[t[1]]
        if k in ('ptr', 'ref', 'fn'):
            return 'p'
        if k == 'c' and t[1].es_valor:
            return self.ks(self.base_enum(t[1])) if t[1].es_enum else 'V_' + self.nt_struct(t)
        return 'o'

    def nt_struct(self, t):
        self.struct(t)
        return self.nt(t)

    def padre(self, t):
        if t[0] in ('sz', 'md'):
            return self.T('System.Array', 'mscorlib')
        d = self.d(t)
        return sustituye(d.padre, t[2] if t[0] == 'c' else (), ()) if d.padre else None

    def args(self, t):
        return t[2] if t[0] == 'c' else ()

    def campos(self, t):
        """Campos de instancia propios: [(Campo, tipo, nombre)]"""
        d = self.d(t)
        r, vis = [], set()
        for c in d.campos:
            if not c.estatico:
                n = 'f_' + san(c.nombre)
                if n in vis:
                    n += '_%d' % c.fila
                vis.add(n)
                r.append((c, sustituye(d.asm.tipo_campo(c), self.args(t), ()), n))
        return r

    def struct(self, t):
        """Asegura la definicion del struct (valor o clase); los de valor quedan en orden de dependencia."""
        if t in self.structs:
            return
        self.structs[t] = None
        try:
            self.struct2(t)
        except NoSoportado as e:   # se conserva el hueco: los campos dificiles quedan opacos
            del self.structs[t]
            raise NoSoportado('campo de %s: %s' % (texto(t), e))

    def struct2(self, t):
        d = self.d(t)
        val = d.es_valor
        n = self.nt(t)
        L, refs = [], []
        if d.completo in FIJOS:
            for ct, nom, ref in FIJOS[d.completo]:
                L.append('%s%s;' % (ct if ct.endswith('*') else ct + ' ', nom))
                if ref:
                    refs.append(nom)
            cs = []
        else:
            cs = self.campos(t)
        prim = t[0] == 'v' and val
        expl = d.flags & 0x18 == 0x10 and cs
        for c, ft, fn in cs:
            ct = CT[t[1]] if prim else self.ct(ft)
            s = '%s%s;' % (ct if ct.endswith('*') else ct + ' ', fn)
            if expl:
                o = d.asm.offsets.get(c.fila, 0)
                s = 'struct { %s%s };' % ('char _p%d[%d]; ' % (c.fila, o) if o else '', s)
            L.append(s)
            if not prim:
                refs += self.refs_de(ft, fn)
        if expl:
            L = ['union { ' + ' '.join(L) + ' };']
        if val and not cs:
            L = ['uint8_t _d[%d];' % max(1, d.tam)]
        p = self.padre(t)
        if val:
            txt = 'struct V_%s { %s };' % (n, ' '.join(L))
        else:
            if p:
                self.struct(p)
            txt = 'struct O_%s : %s { %s };' % (n, 'O_' + self.nt(p) if p else 'Obj', ' '.join(L))
        self.structs[t] = (txt, refs, val)
        self.orden_vt.append(t)

    def refs_de(self, ft, fn):
        if not self.esval(ft):
            return [fn]
        if ft[0] == 'c' and not ft[1].es_enum:
            self.struct(ft)
            return ['%s.%s' % (fn, x) for x in self.structs[ft][1]] if self.structs[ft] else []
        return []

    def refs_todas(self, t):
        self.struct(t)
        r = []
        while t:
            r += self.structs[t][1] if self.structs[t][2] else ['O_%s::%s' % (self.nt(t), x) for x in self.structs[t][1]]   # la hija puede repetir un nombre de la madre
            t = self.padre(t) if not self.structs[t][2] else None
            if t:
                self.struct(t)
        return r

    # ---- jerarquia ----
    def memo(self, cual, k, f):
        z = (cual, k)
        if z not in self._c:
            self._c[z] = f()
        return self._c[z]

    def itfs(self, t):
        def f():
            r = []
            if t[0] == 'sz':
                for n in ('IList`1', 'ICollection`1', 'IEnumerable`1'):
                    r.append(self.T('System.Collections.Generic.' + n, 'mscorlib', (t[1],)))
            x = t
            while x:
                d = self.d(x)
                for i in d.interfaces:
                    i = sustituye(i, self.args(x), ())
                    for j in [i] + self.itfs(i):
                        if j not in r:
                            r.append(j)
                x = self.padre(x)
            return r
        return self.memo('itfs', t, f)

    def clave_sig(self, m, ta):
        m.tipo.asm.firma(m)
        return m.nombre, m.ngen, tuple(sustituye(p, ta, ()) for p in m.pars), sustituye(m.ret, ta, ())

    def vtabla(self, t):
        """[(clave de firma, (tipo, metodo))]"""
        def f():
            p = self.padre(t)
            r = list(self.vtabla(p)) if p else []
            if t[0] in ('sz', 'md'):
                return r
            d, ta = self.d(t), self.args(t)
            for m in d.metodos:
                if not m.virtual or m.estatico:
                    continue
                k = self.clave_sig(m, ta)
                if not m.nuevo:
                    for i in range(len(r) - 1, -1, -1):
                        if r[i][0] == k:
                            r[i] = (k, (t, m))
                            break
                    else:
                        r.append((k, (t, m)))
                else:
                    r.append((k, (t, m)))
            for (bt, bm, _), (dt, dm, _) in d.impls:
                if not self.d(dt).es_interfaz:
                    k = self.clave_sig(dm, self.args(sustituye(dt, ta, ())))
                    for i in range(len(r)):
                        if r[i][0] == k:
                            r[i] = (r[i][0], (t, bm))
            return r
        return self.memo('vt', t, f)

    def ranura(self, t, m):
        def f():
            if self.d(t).es_interfaz:
                return self.d(t).metodos.index(m)
            k = self.clave_sig(m, self.args(t))
            v = self.vtabla(t)
            for i in range(len(v) - 1, -1, -1):
                if v[i][0] == k:
                    return i
            raise NoSoportado('ranura de %s' % m)
        return self.memo('ran', (t, m), f)

    def impl_itf(self, t, it, im):
        """Metodo de t que implementa im de la interfaz it."""
        def f():
            k = self.clave_sig(im, self.args(it))
            x = t
            if t[0] == 'sz' and it[2] and it[1].ns == 'System.Collections.Generic':
                arr = self.d(t)
                pref = {'ICollection`1': 'ICollection_', 'IReadOnlyList`1': 'IReadOnlyList_', 'IReadOnlyCollection`1': 'IReadOnlyCollection_', 'IEnumerable`1': 'IEnumerable_'}.get(it[1].nombre, '')
                for m in arr.metodos:
                    if m.nombre == 'InternalArray__' + pref + im.nombre:
                        arr.asm.firma(m)
                        return self.T('System.Array', 'mscorlib'), m, (t[1],) if m.ngen else ()
            while x:
                d, ta = self.d(x), self.args(x)
                for (bt, bm, _), (dt, dm, _) in d.impls:
                    if dm is im and sustituye(dt, ta, ()) == it:
                        return x, bm, ()
                x = self.padre(x)
            x = t
            while x:
                d, ta = self.d(x), self.args(x)
                for m in d.metodos:
                    if m.nombre == im.nombre and m.virtual and m.publico and self.clave_sig(m, ta) == k:
                        return x, m, ()
                x = self.padre(x)
            if not im.abstracto and im.rva and not im.estatico:   # respuesta por defecto de la propia interfaz
                return it, im, ()
            return None
        return self.memo('ii', (t, it, im), f)

    # ---- alcance ----
    def abierto(self, t):
        """typeof(Lista<>) y similares: solo existen como nombre."""
        if t[0] in ('var', 'mvar'):
            return True
        if t[0] in ('sz', 'md', 'ptr', 'ref'):
            return self.abierto(t[1])
        return t[0] == 'c' and (t[1].ngen > len(t[2]) or any(self.abierto(a) for a in t[2]))

    def cl(self, t):
        """Nombre del descriptor de clase; lo encola para emitir."""
        if t not in self.clases:
            self.clases[t] = True
            if self.abierto(t):
                return 'K_' + self.nt(t)
            d = self.d(t)
            if t[0] in ('sz', 'md'):
                self.cl(t[1])
            elif t[0] in ('ptr', 'ref', 'fn'):
                pass
            else:
                self.ct(t) if self.esval(t) and not self.esenum(t) and t[0] != 'v' else None
                if not d.es_interfaz and t != ('v', 'void'):
                    self.struct(t)
                for a in self.args(t):
                    self.cl(a)
            p = self.padre(t) if d and t[0] not in ('ptr', 'ref', 'fn') else None
            if p:
                self.cl(p)
        return 'K_' + self.nt(t)

    def claves_super(self, t):
        r, x = [], t
        while x:
            r.append(x)
            x = self.padre(x)
        for i in self.itfs(t):
            r.append(self.clave_itf(i))
        return r

    def clave_itf(self, i):
        return ('itf', i[1]) if i[0] == 'c' and i[2] and i[1].es_interfaz else i

    def instancia(self, t):
        if t in self.inst:
            return
        self.inst[t] = True
        self.cl(t)
        for s in self.claves_super(t):
            self.insts_de[s].append(t)
            for (vt, m) in list(self.vllam[s]):
                self.marca_impl(t, vt, m)

    def marca_impl(self, t, vt, m):
        if self.d(vt).es_interfaz:
            for i in self.itfs(t):
                if i[0] == 'c' and vt[0] == 'c' and i[1] is vt[1]:
                    r = self.impl_itf(t, i, m)
                    if r:
                        self.usa(*r)
        else:
            i = self.ranura(vt, m)
            _, (it, im) = self.vtabla(t)[i]
            if not im.abstracto:
                self.usa(it, im, ())

    def vllama(self, t, m):
        k = self.clave_itf(t)
        if (t, m) not in self.vllam[k]:
            self.vllam[k][(t, m)] = True
            for i in list(self.insts_de[k]):
                self.marca_impl(i, t, m)

    def nativa(self, t, m, ma):
        d = self.d(t)
        b = 'n_' + san(d.completo) + '_' + san(m.nombre)
        d.asm.firma(m)
        s = b + ''.join('_' + ('_' if i == 0 else '') + san(texto(p).split('.')[-1].split('/')[-1]) for i, p in enumerate(m.pars))
        n = len(m.pars) + (0 if m.estatico else 1) + len(self.args(t)) + len(ma)
        return s if n in self.nativas.get(s, ()) else b if n in self.nativas.get(b, ()) else None

    def firma_c(self, t, m, ma, nombre):
        ta = self.args(t)
        ps = [] if m.estatico else ['iptr a0' if self.d(t).es_valor else 'Obj *a0']
        o = len(ps)
        for i, p in enumerate(m.pars):
            c = self.ct(sustituye(p, ta, ma))
            ps.append('%s%sa%d' % (c, '' if c.endswith('*') else ' ', i + o))
        r = self.ct(sustituye(m.ret, ta, ma))
        return r, '%s%s%s(%s)' % (r, '' if r.endswith('*') else ' ', nombre, ', '.join(ps))

    def usa(self, t, m, ma):
        """Registra un metodo concreto y devuelve su nombre en C++."""
        k = (t, m, ma)
        if k in self.met:
            return self.met[k][0]
        m.tipo.asm.firma(m)
        s = texto(t) + str(m) + ','.join(map(texto, ma)) + texto(m.ret) + str(m.fila)
        n = 'm_%s_%s_%s' % (self.nt(t)[:70], san(m.nombre)[:40], h6(s))
        self.met[k] = [n, None, None]
        self.cola.append(k)
        return n

    def cctor(self, t):
        for m in self.d(t).metodos:
            if m.nombre == '.cctor':
                return m

    def estatico(self, t):
        """Struct de campos estaticos de un tipo."""
        if t not in self.estat:
            self.estat[t] = None
            d, L, refs = self.d(t), [], []
            for c in d.campos:
                if c.estatico and not c.literal:
                    ft = sustituye(d.asm.tipo_campo(c), self.args(t), ())
                    ct = self.ct(ft)
                    fn = 'f_%s_%d' % (san(c.nombre), c.fila)
                    L.append('%s%s;' % (ct if ct.endswith('*') else ct + ' ', fn))
                    refs += self.refs_de(ft, fn)
            self.estat[t] = (L, refs)
            c = self.cctor(t)
            if c:
                self.usa(t, c, ())
            self.cl(t)
        return 'E_' + self.nt(t)

    def literal(self, tok, asm):
        s = asm.cadena_us(tok & 0xffffff)
        if s not in self.lits:
            self.lits[s] = len(self.lit_l)
            self.lit_l.append(s)
        return 'LIT(%d)' % self.lits[s]

    def dato(self, c):
        if c not in self.datos:
            a = c.tipo.asm
            t = a.tipo_campo(c)
            n = {'i8': 8, 'u8': 8, 'i4': 4, 'u4': 4, 'i2': 2, 'char': 2, 'u1': 1}.get(t[1]) if t[0] == 'v' else t[1].tam
            o = a.off(a.rvas[c.fila])
            self.datos[c] = len(self.dat_l)
            self.dat_l.append(a.b[o:o + n])
        return self.datos[c]

    # ---- bucle ----
    def corre(self):
        while self.cola:
            k = self.cola.popleft()
            self.met[k][1:] = self.traduce(k)

    def traduce(self, k):
        t, m, ma = k
        n = self.met[k][0]
        r, cab = self.firma_c(t, m, ma, n)
        d = self.d(t)
        nom = '%s::%s' % (texto(t), m.nombre)
        pas = ', '.join('a%d' % i for i in range(len(m.pars) + (not m.estatico)))
        intr = INTRINSECAS.get('%s::%s' % (d.completo, m.nombre))
        if intr:
            b = intr(self, t, m, ma)
            if b is not None:
                return cab, '{ %s }' % b
        nat = self.nativa(t, m, ma)
        if nat:
            self.nat_usadas.add(nat)
            ex = [self.cl(x) for x in self.args(t) + ma]
            proto = self.firma_c(t, m, ma, nat)[1]
            if ex:
                proto = proto[:-1] + (', ' if pas else '') + ', '.join('Clase *' for _ in ex) + ')'
            return cab, '{ %s; %s%s(%s); }' % (proto, '' if r == 'void' else 'return ', nat, ', '.join(([pas] if pas else []) + ['&' + x for x in ex]))
        if m.impl & 3 == 3 and d.padre and self.es_delegado(t):
            return cab, self.delegado(t, m, r)
        if m.interno or m.impl & 0x1000 or m.flags & 0x2000:
            self.faltan[nom] += 1
            return cab, '{ %ssin_hacer("%s"); }' % ('' if r == 'void' else 'return *(%s*)' % r, nom.replace('"', "'"))
        try:
            c = Cuerpo(self, t, m, ma, r)
            b = c.texto()
            if c.reg:
                self.con_captura.add(n)   # setjmp: las variables no pueden vivir en registros
            return cab, b
        except (NoSoportado, KeyError, ValueError) as e:
            self.errores[nom] = '%s: %s' % (type(e).__name__, e)
            return cab, '{ %ssin_hacer("%s [%s]"); }' % ('' if r == 'void' else 'return *(%s*)' % r, nom.replace('"', "'"), san(str(e)))

    def es_delegado(self, t):
        p = self.padre(t)
        return bool(p and p[0] == 'c' and p[1].completo == 'System.MulticastDelegate')

    def delegado(self, t, m, r):
        n = len(m.pars)
        if m.nombre == '.ctor':
            raise AssertionError('delegado')
        if m.nombre != 'Invoke':
            return '{ %ssin_hacer("delegado asincrono"); }' % ('' if r == 'void' else 'return *(%s*)' % r)
        ts = [self.ct(sustituye(p, self.args(t), ())) for p in m.pars]
        al = ', '.join('a%d' % (i + 1) for i in range(n))
        return ('{ Deleg *d = (Deleg *)nn(a0); if (d->lista) { Arr *l = (Arr *)d->lista; for (int i = 0; i < l->n - 1; i++) { Obj *x = l->o()[i]; %s(x%s); } '
                'd = (Deleg *)l->o()[l->n - 1]; } if (d->est) return ((%s (*)(%s))d->f)(%s); return ((%s (*)(%s))d->f)(%s); }') % (
            self.met[(t, m, ())][0], ', ' + al if n else '', r, ', '.join(ts), al, r, ', '.join(['Obj *'] + ts), ', '.join(['d->obj'] + ([al] if n else [])))

    def deriva(self, t, completo):
        while t:
            d = self.d(t)
            if d and d.completo == completo:
                return True
            t = self.padre(t) if d else None
        return False

    def emite(self, sal, partes):
        os.makedirs(sal, exist_ok=True)
        for t in list(self.clases):   # todo lo que un descriptor nombra debe existir
            if t[0] not in ('ptr', 'ref', 'fn') and not self.abierto(t):
                for i in self.itfs(t):
                    self.cl(i)
        thunks, K = [], []
        for t in list(self.clases):
            K.append(self.descriptor(t, thunks))
        self.corre()
        assert len(K) == len(self.clases), 'clases nuevas al emitir'
        H = ['#pragma once', '#include "rt/rt.h"']
        H += [self.structs[t][0] + ('\n#define HAY_%s 1' % self.nt(t) if self.structs[t][2] else '') for t in self.orden_vt]
        H += ['extern Clase K_%s;' % self.nt(t) for t in self.clases]
        for t, (L, refs) in self.estat.items():
            H.append('struct S_%s { %s }; extern S_%s E_%s;' % (self.nt(t), ' '.join(L) or 'char _;', self.nt(t), self.nt(t)))
        H += ['extern const uint8_t D_%d[];' % i for i in range(len(self.dat_l))]
        H += [v[1] + ';' for v in self.met.values()]
        escribe(sal, 'tipos.h', '\n'.join(H) + '\n')
        fs = sorted((('CON_CAPTURA ' if v[0] in self.con_captura else '') + v[1] + '\n' + v[2] for v in self.met.values()), key=len, reverse=True)
        for f in os.listdir(sal):
            if re.fullmatch(r'codigo_\d+\.cpp', f) and int(f[7:-4]) >= partes:
                os.remove(os.path.join(sal, f))
        for i in range(partes):
            escribe(sal, 'codigo_%02d.cpp' % i, '#include "tipos.h"\n' + '\n'.join(fs[i::partes]) + '\n')
        G = ['#include "tipos.h"', '#include <cstddef>'] + thunks
        raices = []
        for t, (L, refs) in self.estat.items():
            n = self.nt(t)
            G.append('S_%s E_%s;' % (n, n))
            if refs:
                G.append('static const uint16_t SR_%s[] = {%s};' % (n, ', '.join('offsetof(S_%s, %s)' % (n, x) for x in refs)))
                raices.append('{&E_%s, SR_%s, %d}' % (n, n, len(refs)))
        G += K
        for i, b in enumerate(self.dat_l):
            G.append('alignas(8) const uint8_t D_%d[] = {%s};' % (i, ','.join(map(str, b))))
        lt, off = [], []
        for s in self.lit_l:
            s = [ord(x) for x in {'RB1': 'R', 'Press A to edit': 'Press CROSS to edit'}.get(t, t)] if (t := ''.join(map(chr, s))) else []  # botones de la Vita
            off.append(len(lt))
            lt += [len(s) & 0xffff, len(s) >> 16] + list(s)
        G.append('extern const uint16_t lit_texto[]; extern const uint32_t lit_pos[]; extern const int lit_n, raices_n; extern const Raices raices[];\nconst uint16_t lit_texto[] = {%s};' % ','.join(map(str, lt or [0])))
        G.append('const uint32_t lit_pos[] = {%s}; Obj *lit_obj[%d]; const int lit_n = %d;' % (','.join(map(str, off or [0])), max(1, len(off)), len(off)))
        G.append('const Raices raices[] = {%s}; const int raices_n = %d;' % (', '.join(raices) or '{0,0,0}', len(raices)))
        ex = []
        for e in EXCEPCIONES:
            t = self.T(e, 'mscorlib')
            ex.append('case %d: { Obj *o = nuevo(&K_%s); %s(o, m); return o; }' % (len(ex), self.nt(t), self.met[(t, self.ctor1(t), ())][0]))
        G.append('Obj *crea_exc(int c, Obj *m) { switch (c) { %s } return 0; }' % ' '.join(ex))
        G += self.puentes
        G.append('#include <cstddef>')
        escribe(sal, 'datos.cpp', '\n'.join(G) + '\n')

    def ctor1(self, t):
        for m in self.d(t).metodos:
            if m.nombre == '.ctor' and self.d(t).asm.firma(m).pars == (CAD,):
                return m

    def entrada(self, r, thunks):
        """Puntero para una tabla de metodos; los de tipos de valor necesitan saltar la cabecera del objeto."""
        t, m = r[0], r[1]
        ma = r[2] if len(r) > 2 else ()
        if (t, m, ma) not in self.met:
            return '0'
        n = self.met[(t, m, ma)][0]
        if not self.d(t).es_valor:
            return '(void *)' + n
        z = 't' + n
        if z not in self._c:
            self._c[z] = 1
            rt, cab = self.firma_c(t, m, ma, z)
            thunks.append('static %s { return %s(%s); }' % (cab.replace('iptr a0', 'Obj *a0', 1), n, ', '.join(['(iptr)caja(a0)'] + ['a%d' % (i + 1) for i in range(len(m.pars))])))
        return '(void *)' + z

    def descriptor(self, t, thunks):
        n, d = self.nt(t), self.d(t) if t[0] not in ('ptr', 'ref', 'fn') and not self.abierto(t) else None
        if not d:
            return 'Clase K_%s = {"%s"};' % (n, texto(t))
        G, val = [], self.esval(t)
        ab = d.es_interfaz
        vt = it = refs = args = en = ms = '0'
        nvt = nit = nr = na = ne = nm = 0
        if t in self.inst and not ab:
            v = [self.entrada(x[1], thunks) for x in self.vtabla(t)]
            G.append('static void *const VT_%s[] = {%s};' % (n, ', '.join(v)))
            vt, nvt = 'VT_' + n, len(v)
        I = []
        for i, x in enumerate(self.itfs(t)):
            ran = '0'
            if t in self.inst and not ab:
                e = [self.impl_itf(t, x, m) for m in x[1].metodos]
                e = [self.entrada(y, thunks) if y else '0' for y in e]
                if any(y != '0' for y in e):
                    G.append('static void *const VI_%s_%d[] = {%s};' % (n, i, ', '.join(e)))
                    ran = 'VI_%s_%d' % (n, i)
            I.append('{&K_%s, %s}' % (self.nt(x), ran))
        if I:
            G.append('static const Itf IT_%s[] = {%s};' % (n, ', '.join(I)))
            it, nit = 'IT_' + n, len(I)
        prim = t[0] == 'v' and val or self.esenum(t)
        if t[0] in ('sz', 'md'):
            tam = '0'
        elif ab or t == ('v', 'void'):
            tam = '0'
        elif val:
            tam = 'sizeof(%s)' % self.ct(t)
        else:
            tam = 'sizeof(O_%s)' % n
        if not prim and not ab and t[0] not in ('sz', 'md'):
            r = self.refs_todas(t)
            if r:
                G.append('static const uint16_t RF_%s[] = {%s};' % (n, ', '.join('offsetof(%s_%s, %s)' % ('V' if val else 'O', n, x) for x in r)))
                refs, nr = 'RF_' + n, len(r)
        if self.args(t):
            G.append('static Clase *const AR_%s[] = {%s};' % (n, ', '.join('&K_' + self.nt(a) for a in self.args(t))))
            args, na = 'AR_' + n, len(self.args(t))
        if d.es_enum:
            ev = []
            for c in d.campos:
                if c.literal:
                    k, b = d.asm.consts[c.fila]
                    ev.append('{"%s", %dLL}' % (c.nombre, int.from_bytes(b, 'little', signed=k in (4, 6, 8, 10))))
            if ev:
                G.append('static const Valor EN_%s[] = {%s};' % (n, ', '.join(ev)))
                en, ne = 'EN_' + n, len(ev)
        if not val and not ab and t[0] == 'c' and self.deriva(t, 'RobotGame.THData'):   # campos publicos que recorre DeepClone
            x, L = t, []
            while x:
                L += ['offsetof(O_%s, O_%s::%s)' % (n, self.nt(x), fn) for c, ft, fn in self.campos(x) if c.flags & 7 == 6 and not self.esval(ft) and ft[0] == 'c']
                for c in self.d(x).campos:
                    if c.estatico and c.flags & 7 == 6 and self.deriva(self.d(x).asm.tipo_campo(c), 'RobotGame.THData'):
                        print('AVISO: campo estatico clonable', c)
                x = self.padre(x)
            if L:
                G.append('static const uint16_t MS_%s[] = {%s};' % (n, ', '.join(L)))
                ms, nm = 'MS_' + n, len(L)
        c = self.cctor(t) if t in self.estat else None
        c = self.met.get((t, c, ()), [0])[0] if c else 0
        k0 = [m for m in d.metodos if m.nombre == '.ctor' and (t, m, ()) in self.met and not m.pars] if not val else []
        fl = (1 if val else 0) | (2 if ab else 0) | (4 if d.es_enum else 0) | (8 if t[0] in ('sz', 'md') else 0) | (16 if d.abstracto else 0)
        p = self.padre(t)
        el = '&K_' + self.nt(t[1]) if t[0] in ('sz', 'md') else '&K_' + self.nt(self.base_enum(d)) if d.es_enum and self.cl(self.base_enum(d)) else '0'
        nom = d.nombre if t[0] not in ('sz', 'md') else texto(t).split('.')[-1]
        G.append('Clase K_%s = {"%s", "%s", %s, %s, %s, %d, %s, %d, %s, %d, %s, %d, "%s", %s, %d, %s, %d, %s, %d, (void (*)())%s, (void (*)(Obj *))%s, 0, 0};' % (
            n, nom, d.ns, '&K_' + self.nt(p) if p else '0', el, tam, fl, vt, nvt, it, nit, refs, nr, san(d.asm.nombre + d.completo) if self.args(t) else '', args, na, en, ne, ms, nm,
            c, self.met[(t, k0[0], ())][0] if k0 else 0))
        return '\n'.join(G)


def escribe(c, n, s):
    r = os.path.join(c, n)
    if os.path.isfile(r) and open(r, encoding='utf8').read() == s:
        return   # sin cambios: no se recompila
    with open(r, 'w', encoding='utf8', newline='\n') as f:
        f.write(s)


# ---- metodos que la biblioteca original resuelve por reflexion ----
def _nuevo(tr, t):
    tr.instancia(t)
    c = [m for m in tr.d(t).metodos if m.nombre == '.ctor' and not tr.d(t).asm.firma(m).pars][0]
    return 'Obj *o = nuevo(&%s); %s(o); return o;' % (tr.cl(t), tr.usa(t, c, ()))


def _comparador(gen, obj, itf):
    def f(tr, t, m, ma):
        a = t[2][0]
        si = any(i[0] == 'c' and i[1].completo == itf and i[2] == (a,) for i in tr.itfs(a)) if a[0] in 'cv' else False
        return _nuevo(tr, tr.T('System.Collections.Generic.' + (gen if si else obj), 'mscorlib', (a,)))
    return f


def _crea(tr, t, m, ma):
    if not ma:
        return None
    if tr.esval(ma[0]):
        return '%s x; memset(&x, 0, sizeof x); return x;' % tr.ct(ma[0])
    return _nuevo(tr, ma[0])


def _getgen(tr, t, m, ma):
    c = tr.ct(ma[0])
    return '*(%s*)a2 = ((%s*)((Arr *)a0)->d())[a1];' % (c + ' ', c + ' ')


def _setgen(tr, t, m, ma):
    c = tr.ct(ma[0])
    return '((%s*)((Arr *)a0)->d())[a1] = *(%s*)a2;' % (c + ' ', c + ' ')


def _clona(tr, t, m, ma):
    """THData.DeepClone usa reflexion (GetFields): la lista de campos publicos sale de la tabla de cada clase."""
    th, ro = tr.T('RobotGame.THData'), tr.T('RobotGame.RoomObject')
    tr.vllama(t, m)
    return ('Obj *r = n_System_Object_MemberwiseClone(a0); for (int i = 0; i < r->k->npub; i++) { Obj *v = *(Obj **)((char *)a0 + r->k->pub[i]); '
            'if (es(v, &%s) && !es(v, &%s)) *(Obj **)((char *)r + r->k->pub[i]) = ((Obj *(*)(Obj *))v->k->vt[%d])(v); } return r;') % (tr.cl(th), tr.cl(ro), tr.ranura(t, m))


INTRINSECAS = {
    'RobotGame.THData::DeepClone': _clona,
    'System.Collections.Generic.EqualityComparer`1::CreateComparer': _comparador('GenericEqualityComparer`1', 'ObjectEqualityComparer`1', 'System.IEquatable`1'),
    'System.Collections.Generic.Comparer`1::CreateComparer': _comparador('GenericComparer`1', 'ObjectComparer`1', 'System.IComparable`1'),
    'System.Activator::CreateInstance': _crea,
    'System.Array::GetGenericValueImpl': _getgen, 'System.Array::SetGenericValueImpl': _setgen,
}

BIN = {'add': '+', 'sub': '-', 'mul': '*', 'and': '&', 'or': '|', 'xor': '^'}
IND = {'i1': 'int8_t', 'u1': 'uint8_t', 'i2': 'int16_t', 'u2': 'uint16_t', 'i4': 'int32_t', 'u4': 'uint32_t', 'i8': 'int64_t', 'i': 'iptr',
       'r4': 'float', 'r8': 'double', 'ref': 'Obj *', 'u8': 'uint64_t', 'u': 'iptr'}
KIND = {'i8': 'i8', 'i': 'p', 'u': 'p', 'r4': 'r4', 'r8': 'r8', 'ref': 'o', 'u8': 'i8'}
SUF = {'i4': 'i', 'i8': 'l', 'r4': 'f', 'r8': 'd', 'p': 'p', 'o': 'o'}
UNS = {'i4': 'uint32_t', 'i8': 'uint64_t', 'p': 'uptr'}


class Cuerpo:
    def __init__(self, tr, t, m, ma, ret):
        self.tr, self.t, self.m, self.ma, self.ret = tr, t, m, ma, ret
        self.asm = m.tipo.asm
        self.ta = tr.args(t)
        self.il, loc, self.eh = self.asm.cuerpo(m)
        self.loc = [self.s(x) for x in loc]
        self.pars = ([] if m.estatico else [('ref', t) if tr.d(t).es_valor else t]) + [self.s(p) for p in m.pars]
        self.vars, self.L, self.pila, self.vtn = {}, [], [], {}

    def s(self, t):
        return sustituye(t, self.ta, self.ma)

    # pila: lista de (clase, extra)
    def nom(self, i, k):
        if k not in SUF:
            j = self.vtn.setdefault(k, len(self.vtn))
            n = 's%dv%d' % (i, j)
        else:
            n = 's%d%s' % (i, SUF[k])
        self.vars[n] = CK.get(k, k)
        return n

    def mete(self, k, e, extra=None):
        self.pila.append((k, extra))
        self.L.append('%s = %s;' % (self.nom(len(self.pila) - 1, k), e))

    def saca(self):
        if not self.pila:
            raise NoSoportado('pila vacia')
        k, x = self.pila.pop()
        self.ult = x
        return self.nom(len(self.pila), k), k

    def saca_a(self, t):
        """Saca un valor convertido al tipo C++ de t."""
        n, k = self.saca()
        return self.conv(n, k, t)

    def conv(self, n, k, t):
        kt, c = self.tr.ks(t), self.tr.ct(t)
        if k == kt:
            return n if CK.get(k, k) == c else '(%s)%s' % (c, n)
        if k not in SUF or kt not in SUF:
            raise NoSoportado('conversion %s a %s' % (k, texto(t)))
        return '(%s)%s' % (c, n)

    def tipo(self, tok):
        return self.s(self.asm.tipo_token(tok))

    def metodo(self, tok):
        p, m, ma = self.asm.metodo_cod((tok >> 24, tok & 0xffffff))
        return self.s(p), m, tuple(self.s(x) for x in ma)

    def ini(self, t):
        """Constructor estatico antes de tocar campos estaticos."""
        c = self.tr.cctor(t)
        if c and not (t == self.t and (self.m.nombre == '.cctor' or not self.tr.d(t).flags & 0x100000)):
            self.tr.estatico(t)
            self.L.append('INI(%s);' % self.tr.cl(t))

    def texto(self):
        tr = self.tr
        ins = cil.instrucciones(self.il)
        por = {i[0]: n for n, i in enumerate(ins)}
        salt = set()
        for o, n, v, s in ins:
            if n == 'switch':
                salt |= set(v)
            elif n[0] == 'b' and n not in ('box', 'break') or n.startswith('leave'):
                salt.add(v)
        self.regiones(ins)
        ent = {}
        for r in self.reg:
            for cl in r['cl']:
                ent[cl[3]] = [('o', None)] if cl[0] in (0, 1) else []
                salt.add(cl[3])
            salt.add(r['a'])
        self.ent, muerto, self.cons, self.pref = ent, False, None, None
        ini = {r['a'] for r in self.reg}
        for o, n, v, s in ins:
            if o in salt:
                if o in ent:
                    self.pila = list(ent[o])
                elif muerto:
                    self.pila = []
                    ent[o] = []
                else:
                    ent[o] = list(self.pila)
                self.L.append('L%x:;' % o)
                for i, r in enumerate(self.reg):   # de fuera hacia dentro
                    if r['a'] == o:
                        self.L.append('MARCO(%d); if (SJ(x%d.jb)) goto D%d;' % (r['i'], r['i'], r['i']))
                if o in ini:
                    self.L.append('LI%x:;' % o)
                muerto = False
            elif muerto:
                continue   # codigo inalcanzable
            self.o = o
            muerto = self.ins(n, v, s)
        for r in self.reg:
            self.cola_region(r)
        cab = []
        if not (self.m.nombre == '.cctor') and tr.cctor(self.t) and not tr.d(self.t).flags & 0x100000 and (self.m.estatico or self.m.nombre == '.ctor'):
            tr.estatico(self.t)
            cab.append('INI(%s);' % tr.cl(self.t))
        dec = collections.defaultdict(list)
        for n, c in self.vars.items():
            dec[c].append(n)
        d = [('%s %s;' % (c.rstrip(' *'), ', '.join(('*' if c.endswith('*') else '') + x for x in ns))) for c, ns in dec.items()]
        for i, t in enumerate(self.loc):
            c = tr.ct(t)
            d.append('%s%sl%d; memset(&l%d, 0, sizeof l%d);' % (c, '' if c.endswith('*') else ' ', i, i, i) if c.startswith('V_') else '%s%sl%d = 0;' % (c, '' if c.endswith('*') else ' ', i))
        for r in self.reg:
            d.append('Marco x%d; Obj *ex%d = 0; int fr%d = 0;' % (r['i'], r['i'], r['i']))
        return '{ %s\n%s\n}' % (' '.join(d + cab), '\n'.join(self.L))

    # ---- excepciones ----
    def regiones(self, ins):
        g = {}
        for c in self.eh:
            g.setdefault((c[1], c[2], c[0] in (2, 4) and c[3]), []).append(c)
        rs = [{'a': k[0], 'b': k[0] + k[1], 'cl': v, 'sal': []} for k, v in g.items()]
        rs.sort(key=lambda r: (r['a'], -r['b']))
        # con el mismo tramo, el orden original pone primero lo interior
        orden = {id(r): min(self.eh.index(c) for c in r['cl']) for r in rs}
        rs.sort(key=lambda r: (r['a'], -r['b'], -orden[id(r)]))
        for i, r in enumerate(rs):
            r['i'] = i
        self.reg = rs
        if any(c[0] == 1 for c in self.eh):
            raise NoSoportado('filtro de excepcion')

    def dentro(self, r, o):
        return r['a'] <= o < r['b']

    def etiqueta(self, dst):
        """Salto normal: si vuelve al inicio de su propia region no la reabre."""
        for r in self.reg:
            if r['a'] == dst and self.dentro(r, self.o):
                return 'LI%x' % dst
        return 'L%x' % dst

    def sal(self, dst):
        cr = [r for r in self.reg if self.dentro(r, self.o) and not self.dentro(r, dst)][::-1]
        fin = [r for r in cr if r['cl'][0][0] == 2]
        ult = cr[-1]['i'] if cr else None
        pasos = [('cima_exc = x%d.prev; ' % ult if ult is not None else '') + 'goto %s;' % self.etiqueta(dst)]
        for r in fin[::-1]:
            r['sal'].append(pasos[0])
            pasos[0] = 'cima_exc = x%d.prev; fr%d = %d; goto L%x;' % (r['i'], r['i'], len(r['sal']), r['cl'][0][3])
        self.L.append(pasos[0])

    def cola_region(self, r):
        i = r['i']
        self.L.append('D%d: ex%d = exc_act; cima_exc = x%d.prev;' % (i, i, i))
        if r['cl'][0][0] in (2, 4):
            self.L.append('fr%d = 0; goto L%x;' % (i, r['cl'][0][3]))
            self.L.append('EF%d: switch (fr%d) { case 0: relanza(ex%d); %s }' % (i, i, i, ' '.join('case %d: %s' % (j + 1, s) for j, s in enumerate(r['sal']))))
        else:
            for c in r['cl']:
                t = self.tipo(c[5])
                self.L.append('if (es(ex%d, &%s)) { %s = ex%d; goto L%x; }' % (i, self.tr.cl(t), self.nom(0, 'o'), i, c[3]))
            self.L.append('relanza(ex%d);' % i)

    def salta(self, dst, cond=None):
        if dst not in self.ent:
            self.ent[dst] = list(self.pila)
        self.L.append(('if (%s) ' % cond if cond else '') + 'goto %s;' % self.etiqueta(dst))

    # ---- llamadas ----
    def llama(self, tok, virt):
        tr = self.tr
        t, m, ma = self.metodo(tok)
        if isinstance(m, tuple):
            return self.met_matriz(t, m)
        cons, self.cons = self.cons, None
        pt = [self.s2(p, t, ma) for p in m.pars]
        ar = [self.saca_a(p) for p in pt[::-1]][::-1]
        ret = self.s2(m.ret, t, ma)
        d = tr.d(t)
        if m.estatico:
            return self.resultado(ret, '%s(%s)' % (tr.usa(t, m, ma), ', '.join(ar)))
        q, k = self.saca()
        if cons:
            if not tr.esval(cons):
                q, k = '*(Obj **)%s' % q, 'o'
            else:
                r = self.busca_en_valor(cons, t, m)
                if r:
                    return self.resultado(ret, '%s(%s)' % (tr.usa(r[0], r[1], ma), ', '.join([q] + ar)))
                q, k = self.caja(cons, '*(%s *)%s' % (tr.ct(cons), q)), 'o'
        if d.es_valor:
            return self.resultado(ret, '%s(%s)' % (tr.usa(t, m, ma), ', '.join([q] + ar)))
        if virt and m.virtual and not m.flags & 0x20 and not (d.completo in ('System.Type', 'System.Array', 'System.Delegate', 'System.MulticastDelegate') and tr.nativa(t, m, ma)) and not (d.flags & 0x100 and not d.es_interfaz):
            if m.ngen:
                raise NoSoportado('metodo virtual generico %s' % m)
            tr.vllama(t, m)
            i = tr.ranura(t, m)
            cr = tr.ct(ret)
            f = '(%s(*)(%s))' % (cr + ' ', ', '.join(['Obj *'] + [tr.ct(p) for p in pt]))
            z = self.nom(len(self.pila) + len(ar) + 1, 'o')
            self.L.append('%s = nn(%s);' % (z, q))
            tab = 'itf(%s->k, &%s)[%d]' % (z, tr.cl(t), i) if d.es_interfaz else '%s->k->vt[%d]' % (z, i)
            return self.resultado(ret, '(%s%s)(%s)' % (f, tab, ', '.join([z] + ar)))
        self.resultado(ret, '%s(%s)' % (tr.usa(t, m, ma), ', '.join(['nn(%s)' % q if virt else '(Obj *)' + q] + ar)))

    def s2(self, x, t, ma):
        return sustituye(x, self.tr.args(t), ma)

    def resultado(self, ret, e):
        if ret == ('v', 'void'):
            self.L.append(e + ';')
        else:
            self.mete(self.tr.ks(ret), e)

    def busca_en_valor(self, c, t, m):
        """Implementacion directa de m en el tipo de valor c, si la tiene."""
        tr = self.tr
        if tr.d(t).es_interfaz:
            r = tr.impl_itf(c, t, m)
            return r if r and tr.d(r[0]).es_valor else None
        if m.virtual:
            r = tr.vtabla(c)[tr.ranura(t, m)][1]
            return r if tr.d(r[0]).es_valor else None
        return (t, m) if tr.d(t).es_valor else None

    def caja(self, t, e):
        tr = self.tr
        if not tr.esval(t):
            return e
        if t[0] == 'c' and t[1].completo == 'System.Nullable`1':
            v = t[2][0]
            tr.instancia(v)
            self.vars.setdefault('cx_' + tr.nt(t), tr.ct(t))
            n = 'cx_' + tr.nt(t)
            self.L.append('%s = %s;' % (n, e))
            f = [c[2] for c in tr.campos(t)]
            hv, vl = [x for x in f if x.lower() == 'f_hasvalue'][0], [x for x in f if x.lower() == 'f_value'][0]
            return '(%s.%s ? en_caja(&%s, &%s.%s) : 0)' % (n, hv, tr.cl(v), n, vl)
        tr.instancia(t)
        c = tr.ct(t)
        j = 'bx%d' % len(self.vars)
        self.vars[j] = c
        self.L.append('%s = %s;' % (j, e))
        return 'en_caja(&%s, &%s)' % (tr.cl(t), j)

    def met_matriz(self, t, m):
        nom, ret, pars = m
        n = t[2] if t[0] == 'md' else 1
        c = self.tr.ct(t[1])
        v = self.saca_a(t[1]) if nom == 'Set' else None
        ix = [self.saca()[0] for _ in range(n)][::-1]
        a = self.saca()[0]
        e = '((%s *)indice_md(%s, (const int32_t[]){%s}, %d, sizeof(%s)))' % (c, a, ', '.join(ix), n, c)
        if nom == 'Set':
            self.L.append('*%s = %s;' % (e, v))
        elif nom == 'Get':
            self.mete(self.tr.ks(t[1]), '*' + e)
        elif nom == 'Address':
            self.mete('p', '(iptr)' + e)
        else:
            raise NoSoportado('matriz ' + nom)

    def nuevo(self, tok):
        tr = self.tr
        t, m, ma = self.metodo(tok)
        if isinstance(m, tuple):
            n = len(m[2])
            ix = [self.saca()[0] for _ in range(n)][::-1]
            tr.instancia(t)
            return self.mete('o', 'nuevo_md(&%s, (const int32_t[]){%s}, %d)' % (tr.cl(t), ', '.join('(int32_t)' + x for x in ix), n))
        d = tr.d(t)
        if tr.es_delegado(t):
            f, _ = self.saca()
            x = self.ult
            o, _ = self.saca()
            tr.instancia(t)
            est = '0'
            if x and x[1].estatico:
                inv = [q for q in d.metodos if q.nombre == 'Invoke'][0]
                d.asm.firma(inv)
                est = '1' if len(x[1].pars) == len(inv.pars) else '0'
            return self.mete('o', 'nuevo_deleg(&%s, %s, (void *)%s, %s)' % (tr.cl(t), o, f, est))
        if t == CAD:
            for c in d.metodos:
                if c.nombre == 'CreateString' and d.asm.firma(c).pars == m.pars:
                    ar = [self.saca_a(p) for p in m.pars[::-1]][::-1]
                    return self.mete('o', '%s(%s)' % (tr.usa(t, c, ()), ', '.join(['0'] + ar)))
            raise NoSoportado('new string')
        ar = [self.saca_a(self.s2(p, t, ma)) for p in m.pars[::-1]][::-1]
        f = tr.usa(t, m, ma)
        if d.es_valor:
            k = tr.ks(t)
            z = 'nv%d' % len(self.vars)
            self.vars[z] = tr.ct(t)
            self.L.append('memset(&%s, 0, sizeof %s); %s(%s);' % (z, z, f, ', '.join(['(iptr)&' + z] + ar)))
            return self.mete(k, z)
        tr.instancia(t)
        z = self.nom(len(self.pila) + len(ar) + 1, 'o')
        self.L.append('%s = nuevo(&%s); %s(%s);' % (z, tr.cl(t), f, ', '.join([z] + ar)))
        self.mete('o', z)

    # ---- instrucciones ----
    def lugar(self, tok, n, k):
        """Expresion de un campo de instancia a partir de un objeto, puntero o valor."""
        tr = self.tr
        t, c = self.asm.campo_token(tok)
        t = self.s(t)
        ft = sustituye(c.tipo.asm.tipo_campo(c), tr.args(t), ())
        fn = [x[2] for x in tr.campos(t) if x[0] is c][0]
        if tr.d(t).completo in FIJOS:
            raise NoSoportado('campo interno de ' + texto(t))
        tr.struct(t)
        if k == 'o':
            return ft, '((O_%s *)nn(%s))->%s' % (tr.nt(t), n, fn)
        if k == 'p':
            return ft, '((%s_%s *)%s)->%s' % ('V' if tr.d(t).es_valor else 'O', tr.nt(t), n, fn)
        return ft, ('%s.%s' % (n, fn) if t[0] != 'v' else n)

    def ins(self, n, v, sig):
        tr, L, mete, saca = self.tr, self.L, self.mete, self.saca
        b = n.split('.')
        o = b[0]
        if o == 'nop' or o in ('volatile', 'tail', 'readonly', 'unaligned', 'no', 'break'):
            return
        if o in ('ldarg', 'ldloc', 'ldarga', 'ldloca', 'starg', 'stloc'):
            i = v if v is not None else int(b[1])
            ar = 'arg' in o
            t = (self.pars if ar else self.loc)[i]
            x = ('a%d' if ar else 'l%d') % i
            if o[:2] == 'st':
                L.append('%s = %s;' % (x, self.saca_a(t)))
            elif o[-1] == 'a':
                mete('p', '(iptr)&' + x)
            else:
                mete(tr.ks(t), x)
        elif o == 'ldc':
            if b[1] == 'i4':
                v = v if v is not None else -1 if b[2] == 'm1' else int(b[2])
                mete('i4', str(v) if v != -2**31 else '(-2147483647 - 1)')
            elif b[1] == 'i8':
                mete('i8', '(int64_t)0x%xULL' % (v & (2**64 - 1)))
            elif b[1] == 'r4':
                mete('r4', 'f_bits(0x%xu)' % struct.unpack('<I', struct.pack('<f', v))[0])
            else:
                mete('r8', 'd_bits(0x%xULL)' % struct.unpack('<Q', struct.pack('<d', v))[0])
        elif o == 'ldnull':
            mete('o', '0')
        elif o == 'ldstr':
            mete('o', tr.literal(v, self.asm))
        elif o == 'dup':
            x, k = saca()
            e = self.ult
            self.pila.append((k, e))
            mete(k, x, e)
        elif o == 'pop':
            saca()
        elif o == 'ret':
            if self.ret == 'void':
                L.append('return;')
            else:
                L.append('return %s;' % self.saca_a(self.s(self.m.ret)))
            return True
        elif o == 'br':
            self.salta(v)
            return True
        elif o in ('brfalse', 'brtrue'):
            x, k = saca()
            self.salta(v, ('!' if o == 'brfalse' else '') + x)
        elif o in ('beq', 'bne', 'bge', 'bgt', 'ble', 'blt'):
            y, k2 = saca()
            x, k1 = saca()
            self.salta(v, self.comp({'beq': 'eq', 'bne': 'ne', 'bge': 'ge', 'bgt': 'gt', 'ble': 'le', 'blt': 'lt'}[o], x, k1, y, k2, 'un' in b))
        elif o in ('ceq', 'cgt', 'clt'):
            y, k2 = saca()
            x, k1 = saca()
            mete('i4', self.comp(o[1:], x, k1, y, k2, 'un' in b))
        elif o == 'switch':
            x, _ = saca()
            for i, d in enumerate(v):
                if d not in self.ent:
                    self.ent[d] = list(self.pila)
            L.append('switch ((uint32_t)%s) { %s }' % (x, ' '.join('case %d: goto %s;' % (i, self.etiqueta(d)) for i, d in enumerate(v))))
        elif o == 'leave':
            self.pila = []
            self.ent.setdefault(v, [])
            self.sal(v)
            return True
        elif o == 'endfinally':
            r = [r for r in self.reg if r['cl'][0][0] in (2, 4) and r['cl'][0][3] <= self.o < r['cl'][0][3] + r['cl'][0][4]]
            r = min(r, key=lambda r: r['cl'][0][4])
            L.append('goto EF%d;' % r['i'])
            return True
        elif o == 'throw':
            L.append('lanza_obj(%s);' % saca()[0])
            return True
        elif o == 'rethrow':
            r = [(c[4], r) for r in self.reg for c in r['cl'] if c[0] == 0 and c[3] <= self.o < c[3] + c[4]]
            L.append('relanza(ex%d);' % min(r, key=lambda x: x[0])[1]['i'])
            return True
        elif o in ('add', 'sub', 'mul', 'div', 'rem', 'and', 'or', 'xor'):
            y, k2 = saca()
            x, k1 = saca()
            k = k1 if k1 == k2 else 'r8' if 'r8' in (k1, k2) else 'p' if 'p' in (k1, k2) else 'i8' if 'i8' in (k1, k2) and 'r4' not in (k1, k2) else None
            if k is None or k == 'o' or k not in CK:
                raise NoSoportado('aritmetica %s %s' % (k1, k2))
            c = CK[k]
            if 'ovf' in b:
                c = UNS[k] if 'un' in b else c
                mete(k, 'ovf_%s<%s>(%s, %s)' % (o, c, x, y))
            elif o in ('div', 'rem') and k in UNS:
                c = UNS[k] if 'un' in b else c
                mete(k, '%s_ent<%s>(%s, %s)' % (o, c, x, y))
            elif o == 'rem':
                mete(k, 'fmod%s(%s, %s)' % ('f' if k == 'r4' else '', x, y))
            elif o == 'div':
                mete(k, '%s / %s' % (x, y))
            elif k in UNS:
                mete(k, '(%s)((%s)%s %s (%s)%s)' % (c, UNS[k], x, BIN[o], UNS[k], y))
            else:
                mete(k, '%s %s %s' % (x, BIN[o], y))
        elif o in ('shl', 'shr'):
            y, _ = saca()
            x, k = saca()
            ms = 31 if k == 'i4' else 63 if k == 'i8' else '(sizeof(iptr) * 8 - 1)'
            c = UNS[k] if 'un' in b or o == 'shl' else CK[k]
            mete(k, '(%s)((%s)%s %s (%s & %s))' % (CK[k], c, x, '<<' if o == 'shl' else '>>', y, ms))
        elif o in ('neg', 'not'):
            x, k = saca()
            mete(k, '~' + x if o == 'not' else '-' + x if k in ('r4', 'r8') else '(%s)(0 - (%s)%s)' % (CK[k], UNS[k], x))
        elif o == 'conv':
            self.convierte(b[1:])
        elif o in ('call', 'callvirt'):
            self.llama(v, o == 'callvirt')
        elif o == 'constrained':
            self.cons = self.tipo(v)
        elif o == 'newobj':
            self.nuevo(v)
        elif o == 'ldftn':
            t, m, ma = self.metodo(v)
            f = tr.usa(t, m, ma)
            if tr.d(t).es_valor and not m.estatico:
                raise NoSoportado('delegado a metodo de valor')
            mete('p', '(iptr)&' + f, (t, m))
        elif o == 'ldvirtftn':
            x, _ = saca()
            t, m, ma = self.metodo(v)
            if m.virtual:
                tr.vllama(t, m)
                i = tr.ranura(t, m)
                mete('p', '(iptr)' + ('itf(nn(%s)->k, &%s)[%d]' % (x, tr.cl(t), i) if tr.d(t).es_interfaz else 'nn(%s)->k->vt[%d]' % (x, i)), (t, m))
            else:
                mete('p', '(iptr)&' + tr.usa(t, m, ma), (t, m))
        elif o in ('ldfld', 'ldflda', 'stfld'):
            x, c = self.asm.campo_token(v)
            if c.estatico:
                raise NoSoportado('campo estatico por instancia')
            if o == 'stfld':
                ft = sustituye(c.tipo.asm.tipo_campo(c), tr.args(self.s(x)), ())
                e = self.saca_a(ft)
            q, k = saca()
            ft, lu = self.lugar(v, q, k)
            if o == 'ldfld':
                mete(tr.ks(ft), lu)
            elif o == 'ldflda':
                mete('p', '(iptr)&' + lu)
            else:
                L.append('%s = %s;' % (lu, e))
        elif o in ('ldsfld', 'ldsflda', 'stsfld'):
            t, c = self.asm.campo_token(v)
            t = self.s(t)
            if c.fila in c.tipo.asm.rvas and o == 'ldsflda':
                return mete('p', '(iptr)D_%d' % tr.dato(c))
            ft = sustituye(c.tipo.asm.tipo_campo(c), tr.args(t), ())
            e = self.saca_a(ft) if o == 'stsfld' else None
            self.ini(t)
            lu = '%s.f_%s_%d' % (tr.estatico(t), san(c.nombre), c.fila)
            if o == 'stsfld':
                L.append('%s = %s;' % (lu, e))
            else:
                mete('p' if o[-1] == 'a' else tr.ks(ft), ('(iptr)&' if o[-1] == 'a' else '') + lu)
        elif o in ('ldind', 'stind'):
            e = saca() if o == 'stind' else None
            x, k = saca()
            c = IND[b[1]]
            if e:
                L.append('*(%s *)pp(%s) = (%s)%s;' % (c, x, c, e[0]))
            else:
                mete(KIND.get(b[1], 'i4'), '*(%s *)pp(%s)' % (c, x))
        elif o in ('ldobj', 'stobj', 'initobj', 'cpobj'):
            t = self.tipo(v)
            c = tr.ct(t)
            if o == 'cpobj':
                y, _ = saca()
                L.append('*(%s *)%s = *(%s *)%s;' % (c, saca()[0], c, y))
            elif o == 'stobj':
                e = self.saca_a(t)
                L.append('*(%s *)pp(%s) = %s;' % (c, saca()[0], e))
            elif o == 'initobj':
                L.append('memset((void *)%s, 0, sizeof(%s));' % (saca()[0], c))
            else:
                mete(tr.ks(t), '*(%s *)pp(%s)' % (c, saca()[0]))
        elif o in ('castclass', 'isinst'):
            t = self.tipo(v)
            x, _ = saca()
            if t[0] == 'c' and t[1].completo == 'System.Nullable`1':
                t = t[2][0]
            mete('o', '%s(%s, &%s)' % ('castea' if o == 'castclass' else 'si_es', x, tr.cl(t)))
        elif o == 'box':
            t = self.tipo(v)
            if tr.esval(t):
                e = self.saca_a(t)
                e = self.caja(t, e)
                mete('o', e)
        elif n == 'unbox.any':
            t = self.tipo(v)
            x, _ = saca()
            if not tr.esval(t):
                return mete('o', 'castea(%s, &%s)' % (x, tr.cl(t)))
            if t[0] == 'c' and t[1].completo == 'System.Nullable`1':
                f = [c[2] for c in tr.campos(t)]
                z = 'nu%d' % len(self.vars)
                self.vars[z] = tr.ct(t)
                L.append('memset(&%s, 0, sizeof %s); if (%s) { %s.%s = 1; %s.%s = *(%s *)saca_caja(%s, &%s); }' % (
                    z, z, x, z, f[0], z, f[1], tr.ct(t[2][0]), x, tr.cl(t[2][0])))
                return mete(tr.ks(t), z)
            mete(tr.ks(t), '*(%s *)saca_caja(%s, &%s)' % (tr.ct(t), x, tr.cl(t)))
        elif o == 'unbox':
            t = self.tipo(v)
            mete('p', '(iptr)saca_caja(%s, &%s)' % (saca()[0], tr.cl(t)))
        elif o == 'newarr':
            t = ('sz', self.tipo(v))
            tr.instancia(t)
            mete('o', 'nuevo_arr(&%s, %s)' % (tr.cl(t), saca()[0]))
        elif o == 'ldlen':
            mete('p', '((Arr *)nn(%s))->n' % saca()[0])
        elif o in ('ldelem', 'stelem', 'ldelema'):
            t = self.tipo(v) if v is not None else None
            c = tr.ct(t) if t else IND[b[1]]
            e = None
            if o == 'stelem':
                e = self.saca_a(t) if t else '(%s)%s' % (c, saca()[0])
            i, _ = saca()
            lu = 'elem<%s>(%s, %s)' % (c, saca()[0], i)
            if o == 'stelem':
                L.append('%s = %s;' % (lu, e))
            elif o == 'ldelema':
                mete('p', '(iptr)&' + lu)
            else:
                mete(tr.ks(t) if t else KIND.get(b[1], 'i4'), lu)
        elif o == 'ldtoken':
            h = {4: 'Field', 10: 'Field'}.get(v >> 24, 'Type')
            t = tr.T('System.Runtime%sHandle' % h, 'mscorlib')
            if h == 'Field':
                _, c = self.asm.campo_token(v)
                if c.fila not in c.tipo.asm.rvas:
                    raise NoSoportado('ldtoken de campo')
                e = 'D_%d' % tr.dato(c)
            else:
                x = self.tipo(v)
                e = '&' + tr.cl(x)
            k = tr.ks(t)
            z = 'tk%d' % len(self.vars)
            self.vars[z] = tr.ct(t)
            L.append('%s.f_value = (iptr)%s;' % (z, e))
            mete(k, z)
        elif o == 'sizeof':
            mete('i4', '(int32_t)sizeof(%s)' % tr.ct(self.tipo(v)))
        elif o == 'localloc':
            x = saca()[0]
            mete('p', '(iptr)memset(__builtin_alloca(%s), 0, %s)' % (x, x))
        elif o in ('cpblk', 'initblk'):
            z, y, x = saca()[0], saca()[0], saca()[0]
            L.append('%s((void *)%s, %s%s, (uint32_t)%s);' % ('memcpy' if o == 'cpblk' else 'memset', x, '(void *)' if o == 'cpblk' else '', y, z))
        elif o == 'ckfinite':
            pass
        else:
            raise NoSoportado(n)

    def comp(self, c, x, k1, y, k2, un):
        op = {'eq': '==', 'ne': '!=', 'ge': '>=', 'gt': '>', 'le': '<=', 'lt': '<'}[c]
        if k1 in ('r4', 'r8'):
            if un and c not in ('eq', 'ne'):   # "o no comparable"
                return '!(%s %s %s)' % (x, {'>=': '<', '>': '<=', '<=': '>', '<': '>='}[op], y)
            return '%s %s %s' % (x, op, y)
        if k1 == 'o' or k2 == 'o':
            return '(iptr)%s %s (iptr)%s' % (x, op if c in ('eq', 'ne') else '!=' if un else op, y)
        if k1 != k2:
            k1 = 'p' if 'p' in (k1, k2) else 'i8'
            x, y = '(%s)%s' % (CK[k1], x), '(%s)%s' % (CK[k1], y)
        if un and c not in ('eq', 'ne'):
            return '(%s)%s %s (%s)%s' % (UNS[k1], x, op, UNS[k1], y)
        return '%s %s %s' % (x, op, y)

    def convierte(self, b):
        x, k = self.saca()
        ovf = b[0] == 'ovf'
        if ovf:
            b = b[1:]
        un, d = 'un' in b, b[0]
        if d == 'r':   # conv.r.un
            return self.mete('r8', '(double)(%s)%s' % (UNS[k], x))
        kt, c = KIND.get(d, 'i4'), IND[d]
        if d in ('r4', 'r8'):
            return self.mete(kt, '(%s)%s' % (c, x))
        if ovf:
            return self.mete(kt, 'ovf_conv<%s>(%s%s)' % (c if d != 'u' else 'uptr', '(%s)' % UNS[k] if un and k in UNS else '', x))
        if k in ('r4', 'r8'):   # como el procesador de PC: fuera de rango no satura
            f = 'f2l' if d in ('i8', 'i') else 'f2ul' if d in ('u8', 'u') else 'f2u' if d == 'u4' else 'f2i'
            return self.mete(kt, '(%s)%s(%s)' % (c, f, x))
        if k == 'o':
            return self.mete(kt, '(%s)(iptr)%s' % (c, x))
        if d in ('u8', 'u') and k == 'i4':
            x = '(uint32_t)' + x
        if d == 'u8' and k == 'p':
            x = '(uptr)' + x
        self.mete(kt, '(%s)%s' % (c, x))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('juego'); ap.add_argument('base'); ap.add_argument('salida'); ap.add_argument('--rt', required=True)
    ap.add_argument('--partes', type=int, default=24)
    a = ap.parse_args()
    sys.setrecursionlimit(5000)
    t0 = time.time()
    tr = Traductor(a.juego, a.base, a.rt)
    for e in EXCEPCIONES:
        t = tr.T(e, 'mscorlib')
        tr.instancia(t)
        tr.usa(t, tr.ctor1(t), ())
    for n in ('System.String', 'System.RuntimeType', 'System.Object'):
        tr.instancia(tr.T(n))
    for x in ('string', 'object', 'i4', 'char', 'r4', 'bool'):
        tr.instancia(('sz', ('v', x)))
    t = tr.T('RobotGame.Program')
    ent = [m for m in tr.d(t).metodos if m.nombre == 'Main'][0]
    tr.usa(t, ent, ())
    tr.corre()
    # Pruebas: entrar directamente en cualquier nivel (0: el que toque).
    for k, v in tr.met.items():
        if k[1].tipo.completo == 'RobotGame.Level' and k[1].nombre == 'loadSelectedLevel':
            v[2] = v[2].replace('{', '{ if (nivel_prueba) { a1 = nivel_prueba; nivel_prueba = 0; }', 1)
        elif k[1].tipo.completo == 'RobotGame.ButtonOnOffWall' and k[1].nombre == 'resetRoomObject':
            # Fallo del original (nivel 21): el muro hecho con un objeto no tiene boton; al reiniciar, la partida quedaba a medio reponer.
            v[2], hechos = re.subn(r's2o = nn\(s0o\);(\s*)(\(\(void \(\*\)[^\n]*;)', r'if (s0o) { s2o = s0o;\1\2 }', v[2]); assert hechos == 1
        elif k[1].tipo.completo == 'RobotGame.SpecialRenderAnimationBubble' and k[1].nombre == 'draw':
            # Las teles que ensenan cada arma: el original relee el fotograma entero en cada cuadro solo para dar con un punto negro al azar.
            c, n = v[2].replace('{', '{ Obj *foto = 0; int fotoN = 0;', 1), []
            for de, a_ in ((r's1o = nuevo_arr\(&K_Microsoft_Xna_Framework_Color_arr, s1i\);', 'fotoN = s1i; s1o = 0;'), (r'm_\w+Texture2D_GetData_\w+\(nn\(s0o\), s1o\);', 'foto = nn(s0o);'),
                           (r'(?<=f_colours;)\s*s1p = \(\(Arr \*\)nn\(s1o\)\)->n;', ' s1p = fotoN;'),
                           (r's0p = \(iptr\)&elem<V_Microsoft_Xna_Framework_Color>\(s0o, s1i\);\s*s0i = m_\w+Color_get_R_\w+\(s0p\);', 's0i = texNegro(((O_Microsoft_Xna_Framework_Graphics_Texture *)foto)->f_id, s1i) ? 0 : 255;')):
                c, q = re.subn(de, a_, c); n.append(q)
            assert n == [1, 1, 2, 2], n
            v[2] = c
        elif v[2] and 'DisplayClass2 *)nn(s0o))->f_screenX = ' in v[2] and 'Game1' in k[1].tipo.completo:
            # Pantalla fija: diga lo que diga el archivo de opciones, 1355x768 a pantalla completa.
            c = v[2]
            for campo, valor in (('screenX', '1355'), ('screenY', '768'), ('fullScreen', '1'), ('borderless', '0'), ('vSync', '1')):
                c, n = re.subn(r'(DisplayClass2 \*\)nn\(s0o\)\)->f_%s = )[^;]+;' % campo, r'\g<1>%s;' % valor, c); assert n, campo
            v[2] = c
        elif k[1].tipo.completo == 'RobotGame.OptionsMenuScreen' and k[1].nombre == 'vSyncSelected':
            # Menu MODS: la entrada del vsync (fijo en la Vita) pasa a elegir la letra.
            v[2] = v[2][:v[2].index('{')] + '{ mods_fuente_siguiente(); }\n'
        elif k[1].tipo.completo == 'RobotGame.OptionsMenuScreen' and k[1].nombre == 'SetMenuEntryText' and v[2]:
            i = v[2].rindex('return;')
            v[2] = v[2][:i] + '((O_RobotGame_MenuEntry *)((O_RobotGame_OptionsMenuScreen *)a0)->f_vSyncMenuEntry)->f_text = cad_de(("MODS - Font: " + mods_fuente()).c_str()); ' + v[2][i:]
        elif k[1].tipo.completo in ('RobotGame.OptionsMenuScreen', 'RobotGame.CustomKeysMenu') and v[2]:
            # Opciones: fuera lo que es solo de PC (resolucion, ventana, teclado); los botones, con su nombre de la Vita.
            c, n, opc = v[2], 0, k[1].tipo.nombre == 'OptionsMenuScreen'
            pon = r'f_(%s)MenuEntry;(\s*s2o = nn\(s0o\);\s*\(\(void \(\*\)\(Obj \*, Obj \*\)\)itf\(s2o->k, &K_\w*ICollection_1_RobotGame_MenuEntry\)\[2\]\)\(s2o, s1o\);)'
            if k[1].nombre == '.ctor' and opc:
                c, n = re.subn(pon % 'screenAspect|screenSize|fullscreen|borderless|apply', 'f_applyMenuEntry;', c); assert n == 5, n
            elif k[1].nombre == '.ctor':
                c, n = re.subn(pon % 'Left|Right|Jump|Shoot|PickUp', lambda m: {'Left': 'f_padJump', 'Right': 'f_padShoot', 'Jump': 'f_padPickUp'}.get(m[1], '') + 'MenuEntry;' + m[2] if m[1] in ('Left', 'Right', 'Jump') else m[0][:m[0].index(';') + 1], c); assert n == 5, n
                c, n = re.subn(r'f_changingKeyboard = [^;]+;', 'f_changingKeyboard = 0;', c); assert n == 1, n
                c, n = re.subn(r'(f_KeyboardGamepadMenuEntry;[^}]{0,300}?)m_RobotGame_MenuEntry_add_Selected_\w+\(nn\(s0o\), s1o\);', r'\1', c, count=1); assert n == 1, n
                d = {x: re.findall(r'(LIT\(\d+\));\s*\(\(O_RobotGame_CustomKeysMenu \*\)nn\(s0o\)\)->f_%s = s1o;' % x, c)[-1] for x in ('padShoot', 'padPickUp')}  # ahi el original los tiene cambiados
                for x, y in (('padShoot', 'padPickUp'), ('padPickUp', 'padShoot')):
                    i = c.rindex('->f_%s = s1o;' % x); j = c.rindex(d[x], 0, i); c = c[:j] + d[y] + c[j + len(d[x]):]
            elif k[1].nombre == 'SetMenuEntryText' and not opc:
                c, n = re.subn(r'(s2o = )(\(\(O_RobotGame_CustomKeysMenu \*\)nn\(s2o\)\)->f_pad\w+);', r'\1boton_vita(\2);', c); assert n == 4, n
            elif opc and c.count('IntProtect_') == 4:
                for campo, valor in (('f_X', '1355.0f'), ('f_Y', '768.0f'), (r'f_fullscreen_\w+', '1'), (r'f_borderless_\w+', '0'), (r'f_vSync_\w+', '1')):
                    c, n = re.subn('(%s = )[^;]+;' % campo, lambda m: m[1] + valor + ';', c); assert n == 1, campo
            elif not opc and c.count('f_pickUp = ') == 1 and c.count('readerStringProtect') == 5:  # el original no volvia a leer los del mando
                i = c.index('f_right = s1o;') + 14; j = c.index('f_pickUp = s1o;') + 15
                c = c[:j] + ''.join(c[i:j].replace('f_pickUp', 'f_' + x) for x in ('padJump', 'padShoot', 'padPickUp', 'padGunWheel')) + c[j:]
            v[2] = c
        elif k[1].tipo.completo == 'RobotGame.Controller' and k[1].nombre == 'loadControls':  # con mando, el original no da boton al arma anterior: L
            v[2] = v[2].replace('{', '{ ((O_RobotGame_Controller *)a0)->f_pLastGun = 256;', 1)
        elif k[1].tipo.completo == 'RobotGame.Controller' and k[1].nombre == 'getGun':  # arma elegida tocando la pantalla
            i = v[2].index('goto L', v[2].index('"SuperCrateBox"') if '"SuperCrateBox"' in v[2] else v[2].index('op_Equality'))
            i = v[2].index(';', v[2].index('goto L', i + 6)) + 1  # tras la salida de ese nivel, que no deja cambiar
            i = v[2].index(':', i) + 1
            v[2] = v[2][:i] + ' if (!a1 && arma_tactil >= 0) { int k = arma_tactil; arma_tactil = -1; return ((Arr *)nn(((O_RobotGame_Controller *)a0)->f_gunOrder))->o()[k]; }' + v[2][i:]
        elif k[1].tipo.completo == 'RobotGame.Global' and k[1].nombre == 'project' and os.path.exists('work/atajos/humo.cpp'):  # el humo, solo donde se ve (atajo privado)
            c = v[2]; g = lambda n: 'E_RobotGame_Global.' + re.search(r'\bf_%s_\d+' % n, todo).group(0)
            todo = c + ''.join(x[2] or '' for y, x in tr.met.items() if y[1].tipo.completo == 'RobotGame.Global' and y[1].nombre in ('pressure', 'flowBoundries', 'setBoundries', 'setFlowSize', 'setup'))
            i = re.search(r'\w+Global_copyDensity_\w+\(\);', c).start(); limites = re.search(r'\w+Global_setBoundries_\w+\(\);', c).group(0)
            v[2] = c[:i] + 'float x = ((V_Microsoft_Xna_Framework_Vector2 *)&((O_RobotGame_Player *)nn(elem<Obj *>(((O_RobotGame_Level *)nn(%s))->f_players, 0)))->f_offset)->f_X; if (humo_prueba) humo_echa(%s, x / 16.f); if (humo_rapido) { %s humo(%s, %s, %s, (float)(f2i(x / 16.f) - %s), l0, %s, %s, %s, %s); return; }\n' % ((g('level'), g('density'), limites) + tuple(map(g, ('density', 'flow', 'boundries', 'flowOffsetX', 'maxSmokeMovement', 'flowDampen', 'flowWidth', 'flowHeight')))) + c[i:]
    # Dibujos de los margenes tactiles: que armas tiene el jugador (un bit cada una) y cual lleva. -1: no se esta jugando.
    for k, v in tr.met.items():
        if k[1].tipo.completo == 'RobotGame.GameplayScreen' and k[1].nombre == 'Draw':
            v[2] = v[2].replace('{', '{ jugando = true;', 1)
    todo = ''.join(v[2] or '' for k, v in tr.met.items() if k[1].tipo.completo == 'RobotGame.GameplayScreen')
    nivel = 'E_RobotGame_Global.' + re.search(r'\bf_level_\d+', todo).group(0)
    armas = '''int armas_juego(int *lleva) {
    *lleva = -1; const bool j = jugando; jugando = false; if (!j || !%s) return -1;
    O_RobotGame_Level *n = (O_RobotGame_Level *)%s; if (!n->f_players || !((Arr *)n->f_players)->n) return -1;
    if (n->f_levelName && texto_de(n->f_levelName) == "SuperCrateBox") return 0;
    O_RobotGame_Player *p = (O_RobotGame_Player *)elem<Obj *>(n->f_players, 0); if (!p || !p->f_controller) return -1;
    Arr *o = (Arr *)((O_RobotGame_Controller *)p->f_controller)->f_gunOrder; if (!o) return -1;
    std::string g; if (p->f_playerGun && ((O_RobotGame_Gun *)p->f_playerGun)->f_name) g = texto_de(((O_RobotGame_Gun *)p->f_playerGun)->f_name);
    int r = 0; for (int i = 0; i < 8 && i < (int)o->n; i++) if (o->o()[i]) { const std::string t = texto_de(o->o()[i]); if (t.size() > 1) { r |= 1 << i; if (t == g) *lleva = i; } }
    return r;
}''' % (nivel, nivel)
    donde = '''std::string donde_juego() {
    if (!%s) return "sin nivel"; O_RobotGame_Level *n = (O_RobotGame_Level *)%s; if (!n->f_players || !((Arr *)n->f_players)->n) return "sin jugador";
    O_RobotGame_Player *p = (O_RobotGame_Player *)elem<Obj *>(n->f_players, 0); if (!p) return "sin jugador"; const float *a = (const float *)&p->f_position, *b = (const float *)&p->f_offset; char t[160];
    snprintf(t, sizeof t, "%%s: jugador en %%.0f %%.0f, camara %%.0f %%.0f, vida %%d", n->f_levelName ? texto_de(n->f_levelName).c_str() : "?", a[0], a[1], b[0], b[1], (int)p->f_hp); return t;
}''' % (nivel, nivel)
    boton = '''Obj *boton_vita(Obj *s) {
    static const char *const n[][2] = {{"A", "CROSS"}, {"B", "CIRCLE"}, {"X", "SQUARE"}, {"Y", "TRIANGLE"}, {"LeftShoulder", "TRIANGLE"}, {"RightShoulder", "TRIANGLE"}};
    if (s) { const std::string t = texto_de(s); for (auto &x : n) if (t == x[0]) return cad_de(x[1]); }
    return s;
}'''
    # Pruebas: que salidas tiene el nivel y cruzar una (llama a lo mismo que al tocarla).
    sale = next(v[0] for k, v in tr.met.items() if k[1].tipo.completo == 'RobotGame.TriggerChangeLevel' and k[1].nombre == 'toTrigger')  # las dos variantes hacen lo mismo y no miran el argumento
    salidas = '''int salida_juego(int cruza, int *nivel, int *destinos, int max) {
    *nivel = 0; if (!%s) return 0; O_RobotGame_Level *n = (O_RobotGame_Level *)%s; *nivel = n->f_levelNumber;
    O_System_Collections_Generic_List_1_RobotGame_Trigger *l = (O_System_Collections_Generic_List_1_RobotGame_Trigger *)n->f_triggers; if (!l) return 0;
    int c = 0; for (int i = 0; i < l->f_n; i++) { Obj *o = elem<Obj *>(l->f_v, i); if (!o || !asignable(o->k, &K_RobotGame_TriggerChangeLevel)) continue;
        if (c < max) destinos[c] = ((O_RobotGame_TriggerChangeLevel *)o)->f_levelToLoad;
        if (c++ == cruza) { %s(o, 0, 0); return c; }
    }
    return c;
}''' % (nivel, nivel, sale)
    carga, borra = (next(v[0] for k, v in tr.met.items() if k[1].tipo.completo == 'RobotGame.Level' and k[1].nombre == n) for n in ('loadSelectedLevel', 'reset'))
    salidas += '\nvoid salta_juego(int k) { if (!%s) return; %s(%s); %s(%s, k); }' % (nivel, borra, nivel, carga, nivel)
    tr.puentes = [salidas, armas, donde, boton, 'int nivel_prueba;', 'int arma_tactil = -1;', 'void entrada_juego(Obj *args) { %s(args); }' % tr.met[(t, ent, ())][0]]
    tr.emite(a.salida, a.partes)
    ju = sum(k[1].tipo.asm.nombre == 'TrashTV' for k in tr.met)
    print('traducidos %d metodos (%d del juego), %d clases, %d textos; %.1f s' % (len(tr.met), ju, len(tr.clases), len(tr.lit_l), time.time() - t0))
    print('no soportados: %d | sin funcion nativa: %d' % (len(tr.errores), len(tr.faltan)))
    with open(os.path.join(a.salida, 'informe.txt'), 'w', encoding='utf8') as f:
        for tit, x in (('NO SOPORTADOS', tr.errores), ('SIN FUNCION NATIVA', tr.faltan)):
            f.write('== %s\n' % tit + '\n'.join('%s  %s' % (k, x[k]) for k in sorted(x)) + '\n')


if __name__ == '__main__':
    main()
