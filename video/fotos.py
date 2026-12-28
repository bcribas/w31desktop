# Fotos inventadas para o Gerenciador de Arquivos do video (nada de foto de ninguem): video/fotos.py PASTA
import os, sys
import numpy as np
from PIL import Image, ImageFilter
W, H = 640, 480
PAL = { # ceu em cima, ceu embaixo, sol, montanhas (longe -> perto)
    'praia': ('2f7fc4', 'ffe2a8', 'fff6d0', ('5aa0b8', '2f7f9a', 'e8c98a')), 'serra': ('3c6fb0', 'f7c9a0', 'fff0c0', ('8aa0c0', '4f6f92', '22405a')),
    'por-do-sol': ('41206b', 'ff8a4a', 'ffe08a', ('9a4a70', '5a2a5c', '2a1438')), 'noite': ('050a24', '2a3f78', 'f4f4ff', ('26335c', '151f40', '080d20')),
    'cerrado': ('5aa7d8', 'fbe6b0', 'fffbe0', ('b8a060', '8a7a34', '4c5a20')), 'neblina': ('9fb4bc', 'e8ecea', 'ffffff', ('b0c0c0', '7f9896', '45605e')),
    'inverno': ('7fa6cf', 'eef4fa', 'ffffff', ('c4d6e8', '8fb0cc', 'f2f7fb')), 'ipe': ('4a8fd0', 'fdf0c8', 'fffde8', ('7a9a5a', 'e0a800', '3a5a20')),
    'marte': ('6a2a1a', 'f0a070', 'fff0e0', ('b0583a', '80341f', '46180e')), 'lagoa': ('1f5f8a', 'bfe8e0', 'f8fff0', ('4f9a98', '23706e', '0f4046')),
    'aurora': ('04122a', '1fae7f', 'd8ffe8', ('0f4048', '0a2a34', '04141c')), 'cafezal': ('6fb0d8', 'fff0d0', 'fffbe8', ('8fb060', '4f8030', '3a2414')) }
rgb = lambda h: np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float)
def ridge(r, base, amp): # soma de senos com fases sorteadas: uma serra
    x = np.linspace(0, 1, W); y = np.zeros(W)
    for k in range(1, 8): y += np.sin(2 * np.pi * (x * k * r.uniform(.6, 1.4) + r.random())) / k ** 1.15
    return base + amp * y
os.makedirs(sys.argv[1], exist_ok=True)
for n, (nome, (a, b, sol, m)) in enumerate(PAL.items()):
    r = np.random.default_rng(n + 31); yy, xx = np.mgrid[0:H, 0:W]; t = (yy / H)[..., None] ** 1.2; im = rgb(a) * (1 - t) + rgb(b) * t
    sx, sy = r.uniform(.2, .8) * W, r.uniform(.2, .42) * H; d = np.hypot(xx - sx, yy - sy)[..., None]
    im += (rgb(sol) - im) * np.clip(np.exp(-d / 90) * .8 + (d < 34), 0, 1)
    if nome in ('noite', 'aurora'): s = r.random((H, W)) > .9985; im[s & (yy < H * .6)] = 255
    for i, c in enumerate(m): top = ridge(r, H * (.55 + .15 * i), 26 - 5 * i); k = (yy > top[None, :])[..., None]; im = np.where(k, rgb(c) * (1 - .12 * (yy / H)[..., None]), im)
    im += r.normal(0, 2.5, (H, W, 1)); Image.fromarray(np.clip(im, 0, 255).astype('uint8')).filter(ImageFilter.GaussianBlur(.7)).save(f'{sys.argv[1]}/{nome}.jpg', quality=90)
