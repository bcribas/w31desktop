#!/usr/bin/env python3
# Monta o video a partir das cenas gravadas: [IDIOMA=en] video/montar.py h|v [cena...] -> video/w31-x[-en].mp4 (1920x1080) ou w31-instagram[-en].mp4 (1080x1920)
# Cada cena dura um numero inteiro de compassos da trilha (2 s): os cortes caem na batida.
import json, os, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image, ImageDraw, ImageFont
F = sys.argv[1]; h = F == 'h'; W, H = (1920, 1080) if h else (1080, 1920); FPS = 60 if h else 30
EN = os.environ.get('IDIOMA') == 'en'; SUF = '-en' if EN else ''; AQUI = os.path.dirname(os.path.abspath(__file__)); B = f'{AQUI}/bruto/{F}{SUF}'; T = f'{B}/m'; os.makedirs(T, exist_ok=True); SR = 48000
# cena, segundos, legenda (| = linha nova em pe'), opcoes
CENAS = [('abre', 4, None, {}),
    ('programas', 4, 'Gerenciador de Programas,|com grupos e duplo clique', {}),
    ('apps', 6, 'Os programas de hoje,|com moldura de 1992', {}),
    ('minimiza', 4, 'Minimizou?|Vira ícone na mesa', {'sobe': 0 if h else 300}),
    ('desktops', 8, 'Desktops virtuais,|com miniaturas ao vivo', {}),
    ('arquivos', 6, 'Gerenciador de Arquivos,|agora com miniaturas', {}),
    ('cores', 8, '13 esquemas de cores,|trocados na hora', {}),
    ('barra', 4, 'Barra flutuante: avisos,|volume, rede, relógio', {}),
    ('minas', 6, 'Campo Minado?|Claro que tem', {'perto': 2 if h else 1.8, 'lado': h}),
    ('linhas', 2, 'E protetor de tela,|como manda a época', {'pula': 1.6}),
    ('letreiro', 2, 'E protetor de tela,|como manda a época', {'pula': 1.5 if h else 2.2}),
    ('fim', 4, None, {})]
if EN: # as mesmas cenas, na mesma ordem
    LEG = dict(programas='Program Manager,|groups, double-clicks and all', apps='Today’s apps,|in 1992 frames', minimiza='Minimized windows|become icons', desktops='Virtual desktops,|with live thumbnails', arquivos='File Manager,|now with thumbnails', cores='13 color schemes,|switched on the fly',
        barra='Floating bar: notifications,|volume, network, clock', minas='Minefield?|Of course', linhas='And screen savers,|as the era demands', letreiro='And screen savers,|as the era demands')
    CENAS = [(n, d, LEG.get(n), o) for n, d, l, o in CENAS]
def _(en, pt): return en if EN else pt
fonte = lambda t, neg=True: ImageFont.truetype(f'/usr/share/fonts/liberation-sans-fonts/LiberationSans-{"Bold" if neg else "Regular"}.ttf', t)
NAVY, CINZA, TEAL = (0, 0, 128, 255), (192, 192, 192, 255), (0, 128, 128, 255); PRETO, BRANCO, ESCURO = (0, 0, 0, 255), (255, 255, 255, 255), (128, 128, 128, 255)
def janela(w, a, titulo, u=3, barra=60): # uma caixa de dialogo do 3.1; u: tamanho de um ponto
    im = Image.new('RGBA', (w, a), PRETO); d = ImageDraw.Draw(im); q = lambda c, x, y, l, k: d.rectangle((x, y, x + l - 1, y + k - 1), c)
    q(NAVY, u, u, w - 2 * u, a - 2 * u); o = 5 * u; q(PRETO, o - u, o - u, w - 2 * o + 2 * u, a - 2 * o + 2 * u); q(NAVY, o, o, w - 2 * o, barra); q(PRETO, o, o + barra, w - 2 * o, u); q(BRANCO, o, o + barra + u, w - 2 * o, a - 2 * o - barra - u)
    q(CINZA, o, o, barra, barra); q(PRETO, o + barra, o, u, barra); m = barra // 2; q(ESCURO, o + m - 5 * u, o + m, 11 * u, 2 * u); q(PRETO, o + m - 6 * u, o + m - u, 11 * u, 2 * u); q(BRANCO, o + m - 5 * u, o + m - u, 9 * u, u)
    d.text((w / 2, o + barra / 2), titulo, BRANCO, fonte(int(barra * .68)), 'mm'); return im, d
def botao(im, x, y, w, a, t, u=3, dentro=False):
    d = ImageDraw.Draw(im); d.rounded_rectangle((x, y, x + w, y + a), u, PRETO); k = 2 * u; d.rectangle((x + k, y + k, x + w - k, y + a - k), CINZA)
    if not dentro: d.rectangle((x + k, y + k, x + w - k, y + k + u - 1), BRANCO); d.rectangle((x + k, y + k, x + k + u - 1, y + a - k), BRANCO); d.rectangle((x + k, y + a - k - 2 * u, x + w - k, y + a - k), ESCURO); d.rectangle((x + w - k - 2 * u, y + k, x + w - k, y + a - k), ESCURO)
    j = u if dentro else 0; d.text((x + w / 2 + j, y + a / 2 + j), t, PRETO, fonte(int(a * .5)), 'mm')
def legenda(t, lado=False): # uma barra de titulo ativa, do tamanho do texto
    ls = [t.replace('|', ' ')] if h and not lado else t.split('|'); f = fonte(54 if h else 66); e = 1.18; al = f.size * e
    w = int(max(f.getlength(l) for l in ls)) + 90; a = int(al * len(ls)) + 50; u = 3; im = Image.new('RGBA', (w, a), PRETO); d = ImageDraw.Draw(im)
    d.rectangle((u, u, w - u - 1, a - u - 1), CINZA); d.rectangle((4 * u, 4 * u, w - 4 * u - 1, a - 4 * u - 1), PRETO); d.rectangle((5 * u, 5 * u, w - 5 * u - 1, a - 5 * u - 1), NAVY)
    for i, l in enumerate(ls): d.text((w / 2, a / 2 + (i - (len(ls) - 1) / 2) * al), l, BRANCO, f, 'mm')
    return im
def seta(k=5): # o ponteiro
    p = ['X', 'XX', 'X.X', 'X..X', 'X...X', 'X....X', 'X.....X', 'X......X', 'X.......X', 'X........X', 'X.....XXXXX', 'X..X..X', 'X.X X..X', 'XX  X..X', 'X    X..X', '     X..X', '      XX']
    im = Image.new('RGBA', (12, 17)); [im.putpixel((x, y), PRETO if c == 'X' else BRANCO) for y, l in enumerate(p) for x, c in enumerate(l) if c != ' ']; return im.resize((12 * k, 17 * k), 0)
def icone(t): p = f'{B}/icone{t}.png'; subprocess.run(['rsvg-convert', '-w', str(t), '-h', str(t), f'{AQUI}/../data/icons/w31-progman.svg', '-o', p], check=True); return Image.open(p).convert('RGBA')
def cola(fundo, im, x, y): fundo.alpha_composite(im, (int(x), int(y)))

ENC = ['-c:v', 'libx264', '-preset', 'veryfast', '-qp', '6', '-pix_fmt', 'yuv420p', '-colorspace', 'bt709', '-color_primaries', 'bt709', '-color_trc', 'bt709', '-color_range', 'tv', '-threads', '4']
YUV = 'scale=out_color_matrix=bt709:out_range=tv:flags=accurate_rnd+full_chroma_int,format=yuv420p'
def ff(*a, **k): return subprocess.run(['ffmpeg', '-v', 'error', '-y', *a], check=True, **k)
def clarao(n): # o instante do clarao que marca o zero
    r = subprocess.run(['ffmpeg', '-v', 'error', '-t', '4', '-i', f'{B}/{n}.mkv', '-vf', 'scale=16:16:flags=area,format=gray', '-f', 'rawvideo', '-'], capture_output=True).stdout
    m = np.frombuffer(r, 'u1').reshape(-1, 256).mean(1); i = next((i for i in range(1, len(m)) if m[i] - m[i - 1] > 12), None)
    if i is None: raise SystemExit(f'{n}: sem o clarao de sincronia')
    return i / 60 - .035 # o comando leva uns dois quadros ate a tela
def eventos(n): return json.load(open(f'{B}/{n}.json'))
def cartao_abre(): # a mensagem que abre o video, e o ponteiro que aperta OK
    tx = _(['This is Linux,', 'in 2026.'], ['Isto é Linux,', 'em 2026.']) ; w, a = (1060, 500) if h else (960, 640); r = []
    for ap in (0, 1):
        im, d = janela(w, a, 'w31'); ic = icone(192); cola(im, ic, 80, (a - 40) // 2 - 96 if h else 150)
        for i, l in enumerate(tx): d.text((330 if h else 310, (112 if h else 175) + i * 104), l, PRETO, fonte(92 if h else 88))
        botao(im, w // 2 - 130, a - 135, 260, 88, 'OK', 3, ap); r.append(im)
    return r
def monta(c):
    n, dur, leg, o = c; saida = f'{T}/{n}.mp4'; sons = []
    if n == 'fim':
        im = Image.new('RGBA', (W, H), TEAL); w, a = (1360, 700) if h else (1000, 1000); d_, d = janela(w, a, _('About w31', 'Sobre o w31')); ic = icone(224)
        cola(d_, ic, 100 if h else w // 2 - 112, 190 if h else 130); x = 390 if h else w / 2; an = 'ls' if h else 'ms'
        d.text((x, 300 if h else 500), 'w31', PRETO, fonte(150), an)
        for i, l in enumerate(_(['A real Linux desktop,', 'with the looks of 1992'], ['Um desktop Linux de verdade,', 'com a cara de 1992'])): d.text((x, (385 if h else 590) + i * 64), l, PRETO, fonte(54), an)
        d.rectangle((90, 500 if h else 705, w - 90, 502 if h else 707), ESCURO)
        for i, l in enumerate(_(['9 programs in C, on top of the river compositor', 'Vibe-coded with Claude'], ['9 programas em C, sobre o compositor river', 'Feito em vibe coding, com o Claude'])): d.text((w / 2, (565 if h else 780) + i * 62), l, PRETO, fonte(46 if h else 42, False), 'ms')
        cola(im, d_, (W - w) // 2, (H - a) // 2 - (0 if h else 120)); im.save(f'{T}/fim.png')
        ff('-loop', '1', '-r', str(FPS), '-t', str(dur + 1.4), '-i', f'{T}/fim.png', '-vf', YUV, *ENC, saida); return saida, sons
    e = eventos(n); z = clarao(n); t0 = e[0][0] + o.get('pula', 0); t1 = e[-1][0]; segs, x = [], t0
    for t, q in e:
        if q == 'corta': segs.append((x, t))
        if q == 'volta': x = t - .1
    segs.append((x, t1)); tot = sum(b - a for a, b in segs); v = max(1, tot / dur)
    def onde(t): # instante da gravacao -> instante na cena pronta
        s = 0
        for a, b in segs:
            if t <= b: return (s + max(0, t - a)) / v
            s += b - a
    for t, q in e:
        if q in ('clique', 'tecla', 'aviso', 'volume', 'vitoria') and t >= t0: sons.append((onde(t), q))
    print(f'{n:10} {tot:5.1f}s -> {dur}s  x{v:.2f}', flush=True)
    fl = ''.join(f'[0]trim={a + z}:{b + z},setpts=PTS-STARTPTS[s{i}];' for i, (a, b) in enumerate(segs)) + ''.join(f'[s{i}]' for i in range(len(segs))) + f'concat={len(segs)},setpts=PTS/{v},tpad=stop=-1:stop_mode=clone,trim=0:{dur},fps={FPS},format=gbrp'
    k = o.get('perto')
    if k: j = {'h': (480, 235), 'v': (270, 375)}[F]; cw, ch = int(W / k) // 2 * 2, int(H / k) // 2 * 2; fl += f',crop={cw}:{ch}:{min(max(0, j[0] * 2 - cw // 2), W - cw)}:{min(max(0, j[1] * 2 - ch // 2 + (40 if h else 160)), H - ch)},scale={W}:{H}:flags={"neighbor" if k == int(k) else "lanczos"}'
    if o.get('sobe'): fl += f',crop={W}:{H - o["sobe"]}:0:{o["sobe"]},pad={W}:{H}:0:0:0x008080'
    ent = ['-i', f'{B}/{n}.mkv']
    if leg:
        im = legenda(leg, o.get('lado')); im.save(f'{T}/{n}.png'); ent += ['-i', f'{T}/{n}.png']; y = 1080 - 38 - im.height if h else 1330 - (0 if not o.get('sobe') else 110)
        ent2 = '0' if n == 'letreiro' else f'(1-min(1,t/0.16))*(1-min(1,t/0.16))*90' # a legenda sobe para o lugar
        fl += f"[f];[f][1]overlay=x={60 if o.get("lado") else "(W-w)/2"}:y='{y}+{ent2}':format=gbrp"
    if n == 'abre':
        a, b = cartao_abre(); a.save(f'{T}/a.png'); b.save(f'{T}/b.png'); s = seta(); s.save(f'{T}/s.png'); x, y = (W - a.width) // 2, (H - a.height) // 2 - (0 if h else 160); bx, by = x + a.width // 2 + 20, y + a.height - 100
        ent += ['-i', f'{T}/a.png', '-i', f'{T}/b.png', '-i', f'{T}/s.png']; k = 'min(1,max(0,(t-2.1)/0.8))'; k = f'({k}*{k}*(3-2*{k}))'
        fl += f"[f];[f][1]overlay={x}:{y}:enable='lt(t,3.2)':format=gbrp[g];[g][2]overlay={x}:{y}:enable='between(t,3.2,3.4)':format=gbrp[i];[i][3]overlay=x='{W * .9}+({bx}-{W * .9})*{k}':y='{H * .86}+({by}-{H * .86})*{k}':format=gbrp"; sons.append((3.2, 'clique')); sons.append((0, 'sino'))
    ff(*ent, '-filter_complex', fl + ',' + YUV, '-r', str(FPS), '-t', str(dur), *ENC, saida); return saida, sons

def le(p): # um .wav do projeto, em 48 kHz estereo
    r = subprocess.run(['ffmpeg', '-v', 'error', '-i', p, '-f', 'f32le', '-ac', '2', '-ar', str(SR), '-'], capture_output=True, check=True).stdout; return np.frombuffer(r, 'f4').reshape(-1, 2)
if __name__ == '__main__': # com nomes de cenas, refaz so essas e aproveita as outras
    so = sys.argv[2:]
    def faz(c):
        g = f'{T}/{c[0]}.sons'
        if so and c[0] not in so and os.path.exists(g): return f'{T}/{c[0]}.mp4', json.load(open(g))
        x = monta(c); json.dump(x[1], open(g, 'w')); return x
    with ThreadPoolExecutor(6) as ex: r = list(ex.map(faz, CENAS))
    total = sum(c[1] for c in CENAS); mus = f'{T}/musica.wav'; subprocess.run([sys.executable, f'{AQUI}/musica.py', mus, str(total // 2)], check=True); m = le(mus).copy() * .62
    S = f'{AQUI}/../data/sounds/'; k = np.arange(int(.03 * SR)) / SR; g = np.random.default_rng(3); som = {'sino': (le(S + 'bell.wav'), .5), 'aviso': (le(S + 'knock.wav'), .8), 'volume': (le(S + 'tick.wav'), .8), 'vitoria': (le(S + 'win.wav'), .9)}
    est = lambda x: np.stack([x, x], 1); som['clique'] = (est(g.normal(0, .5, len(k)) * np.exp(-k / .0022) + .5 * np.sin(2 * np.pi * 2100 * k) * np.exp(-k / .003)), .5); som['tecla'] = (est(g.normal(0, .5, len(k)) * np.exp(-k / .004)), .16)
    ganho = np.ones(len(m)); fx = np.zeros_like(m); t0 = 0
    for c, (_, sons) in zip(CENAS, r):
        for t, q in sons:
            if t is None or t >= c[1]: continue
            x, a = som[q]; i = int((t0 + t) * SR); x = x[:len(fx) - i]; fx[i:i + len(x)] += x * a
            if q in ('vitoria', 'aviso'): j = np.arange(len(ganho)) / SR - (t0 + t); d = len(x) / SR; ganho = np.minimum(ganho, 1 - .55 * np.clip(np.minimum((j + .08) / .08, (d + .35 - j) / .35), 0, 1)) # a musica abaixa para o som passar
        t0 += c[1]
    a = m * ganho[:, None] + fx; a = np.tanh(a * 2.1); a *= .63 / np.abs(a).max()
    with wave.open(f'{T}/som.wav', 'wb') as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((a * 32767).astype('<i2').tobytes())
    open(f'{T}/lista', 'w').write(''.join(f"file '{p}'\n" for p, _ in r)); fim = f'{AQUI}/w31-{"x" if h else "instagram"}{SUF}.mp4'
    ff('-f', 'concat', '-safe', '0', '-i', f'{T}/lista', '-i', f'{T}/som.wav', '-map', '0:v', '-map', '1:a', '-c:v', 'libx264', '-preset', 'slow', '-crf', '17', '-maxrate', '12M', '-bufsize', '24M', '-profile:v', 'high', '-pix_fmt', 'yuv420p', '-g', str(FPS * 2),
       '-colorspace', 'bt709', '-color_primaries', 'bt709', '-color_trc', 'bt709', '-color_range', 'tv', '-c:a', 'aac', '-b:a', '192k', '-shortest', '-movflags', '+faststart', '-map_metadata', '-1', '-metadata', 'title=w31', fim)
    print(fim, os.path.getsize(fim) >> 20, 'MB')
