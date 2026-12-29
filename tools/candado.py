"""Las mejoras de velocidad (work/atajos) repiten cuentas del juego: en el paquete publico van cifradas.
La llave sale de los archivos del juego, asi que solo las abre quien tiene su copia.

Uso: candado.py cierra <carpeta del juego> | abre <carpeta del juego> | comprueba
"""
import glob
import hashlib
import json
import os
import sys
import zlib

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ATAJOS = os.path.join(RAIZ, 'work', 'atajos')
CANDADO = os.path.join(RAIZ, 'atajos.candado')
NOMBRES = ('humo.cpp', 'efectos_rapidos.cpp')
MARCA = b'ATAJOS1\n'


def llave(juego):
    # Se usa el contenido entero, no su huella publicada: con la huella del README no se puede abrir.
    h = hashlib.sha256(b'llave de los atajos')
    for r in [os.path.join(juego, 'TrashTV.exe')] + sorted(glob.glob(os.path.join(juego, 'Content', 'shaders', '*.xnb'))):
        with open(r, 'rb') as f:
            h.update(f.read())
    return h.digest()


def claro():
    d = {}
    for n in NOMBRES:
        with open(os.path.join(ATAJOS, n), 'rb') as f:
            d[n] = f.read().replace(b'\r\n', b'\n').decode('utf8')
    return json.dumps(d, sort_keys=True).encode()


def mezcla(datos, clave, huella):
    s = hashlib.shake_256(clave + huella).digest(len(datos))
    return (int.from_bytes(datos, 'little') ^ int.from_bytes(s, 'little')).to_bytes(len(datos), 'little')


def main():
    orden = sys.argv[1]
    if orden == 'cierra':
        t = claro()
        huella = hashlib.sha256(t).digest()
        with open(CANDADO, 'wb') as f:
            f.write(MARCA + huella + mezcla(zlib.compress(t, 9), llave(sys.argv[2]), huella))
        print('atajos cerrados en atajos.candado')
        return
    with open(CANDADO, 'rb') as f:
        b = f.read()
    assert b.startswith(MARCA), 'atajos.candado no se entiende'
    huella, resto = b[len(MARCA):len(MARCA) + 32], b[len(MARCA) + 32:]
    if orden == 'comprueba':
        if hashlib.sha256(claro()).digest() != huella:
            sys.exit('atajos.candado esta atrasado: python tools/candado.py cierra "<carpeta del juego>"')
        return
    try:
        t = zlib.decompress(mezcla(resto, llave(sys.argv[2]), huella))
    except zlib.error:
        t = b''
    if hashlib.sha256(t).digest() != huella:
        sys.exit('No se pueden abrir los atajos: los archivos del juego no son los de la version admitida.')
    os.makedirs(ATAJOS, exist_ok=True)
    for n, x in json.loads(t).items():
        assert n in NOMBRES
        if not os.path.exists(os.path.join(ATAJOS, n)):   # nunca pisa los que ya hay
            with open(os.path.join(ATAJOS, n), 'wb') as f:
                f.write(x.encode('utf8'))
    print('atajos de velocidad abiertos con tu copia del juego')


if __name__ == '__main__':
    main()
