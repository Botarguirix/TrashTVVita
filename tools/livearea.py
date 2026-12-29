# Imagenes de la burbuja y el LiveArea a partir de work/livearea/fuente/ (arte del juego: no sale de este PC).
# Uso: python tools/livearea.py   ->  work/livearea/{icon0,pic0,bg,startup}.png y carga.dat (si existen, el VPK las usa)
import zlib
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

D = Path(__file__).resolve().parent.parent / 'work' / 'livearea'

def lee(n):
    return Image.open(D / 'fuente' / (n + '.png')).convert('RGB')

def llena(im, w, h, x=0.5, y=0.5):
    """Escala hasta cubrir w x h y recorta; x,y dicen que parte se conserva."""
    k = max(w / im.width, h / im.height)
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    a, b = round((im.width - w) * x), round((im.height - h) * y)
    return im.crop((a, b, a + w, b + h))

def guarda(im, n):
    # La consola solo instala PNG de 256 colores (si no, error 0x8010113D).
    paleta = im.quantize(256, method=Image.MEDIANCUT)
    im.quantize(palette=paleta, dither=Image.FLOYDSTEINBERG).save(D / n, optimize=True)

# La burbuja es redonda: el dibujo va algo mas pequeno, sobre el mismo desenfocado, para no cortar el nombre.
icono = llena(lee('icono'), 128, 128).filter(ImageFilter.GaussianBlur(6))
borde = Image.new('L', (108, 108), 0)
ImageDraw.Draw(borde).rectangle((6, 6, 101, 101), fill=255)
icono.paste(llena(lee('icono'), 108, 108), (10, 8), borde.filter(ImageFilter.GaussianBlur(3)))
guarda(icono, 'icon0.png')
guarda(llena(lee('cartel'), 960, 544), 'pic0.png')         # al abrir el juego
# La misma, para que el juego la tenga puesta mientras carga (si no, se queda en negro): RGBA comprimido.
(D / 'carga.dat').write_bytes(zlib.compress(llena(lee('cartel'), 960, 544).convert('RGBA').tobytes(), 9))
guarda(llena(lee('fondo'), 840, 500, x=1.0), 'bg.png')     # los personajes estan a la derecha
# Boton de Iniciar: el logo limpio, sin fondo (deja ver el de detras).
logo = Image.open(D / 'fuente' / 'logo.png').convert('RGBA')
logo = logo.resize((272, round(logo.height * 272 / logo.width)), Image.LANCZOS)
boton = Image.new('RGBA', (280, 158), (0, 0, 0, 0))
boton.paste(logo, (4, (158 - logo.height) // 2))
boton.quantize(256, method=Image.FASTOCTREE).save(D / 'startup.png', optimize=True)
