"""Icono y LiveArea provisionales, dibujados aqui (sin arte del juego). PNG de 8 bits con paleta completa, o la Vita no instala."""
import os
from PIL import Image, ImageDraw, ImageFont
S = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'sce_sys')


def tele(w, h, txt):
    im = Image.new('RGB', (w, h), (24, 26, 34)); d = ImageDraw.Draw(im); k = min(w, h)
    a = [w / 2 - k * .36, h / 2 - k * .26, w / 2 + k * .36, h / 2 + k * .30]
    for s in (-1, 1): d.line([w / 2, a[1], w / 2 + s * k * .16, a[1] - k * .14], fill=(150, 156, 170), width=max(2, k // 50))
    d.rounded_rectangle(a, k * .07, fill=(88, 104, 62)); p = [a[0] + k * .05, a[1] + k * .05, a[2] - k * .17, a[3] - k * .05]
    d.rounded_rectangle(p, k * .04, fill=(12, 14, 18)); b = (p[2] - p[0] - k * .04) / 6
    for i, c in enumerate([(220, 220, 220), (214, 200, 60), (70, 190, 200), (80, 180, 80), (190, 70, 170), (200, 60, 50)]):
        d.rectangle([p[0] + k * .02 + i * b, p[1] + k * .03, p[0] + k * .02 + (i + 1) * b - 1, p[3] - k * .03], fill=c)
    for i in range(2): d.ellipse([a[2] - k * .13, a[1] + k * (.08 + .14 * i), a[2] - k * .04, a[1] + k * (.17 + .14 * i)], fill=(30, 32, 36))
    if txt:
        f = ImageFont.load_default(size=int(k * .11)); d.text((w / 2, h * .9), 'TRASH TV', font=f, fill=(210, 80, 50), anchor='mm')
    return im


for n, w, h, t in (('icon0.png', 128, 128, 0), ('pic0.png', 960, 544, 1), ('livearea/contents/bg.png', 840, 500, 0), ('livearea/contents/startup.png', 280, 158, 0)):
    q = tele(w, h, t).quantize(255); p = q.getpalette(); q.putpalette((p + [0] * 768)[:768]); q.save(os.path.join(S, n), bits=8)
    z = Image.open(os.path.join(S, n)); assert z.mode == 'P' and len(z.getpalette()) == 768 and 'transparency' not in z.info, n
