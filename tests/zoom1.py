# Tamanho da interface: muda com tudo aberto, sem reiniciar nada; textos continuam cabendo; e em monitor com escala tudo sai nitido.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
backup(); sh('killapps; rm -f ~/.config/w31/wm.ini; w31ctl reload')
PM = 'w31-progman'
def pmw(): return next(w for w in st().all if w.app == PM)
def zoom(): return tuple(map(float, re.search(r'^zoom (\S+) (\S+)', sh('w31ctl list'), re.M).groups()))
pids = lambda: sh('pgrep -x w31-wm; pgrep -x w31-bar; pgrep -x w31-progman; pgrep -x w31-control; pgrep -x w31-mines; pgrep -x w31-fileman').split()
def settle(): # ate as janelas pararem de mudar
    a = sh('w31ctl list')
    for _ in range(30):
        time.sleep(.2); b = sh('w31ctl list')
        if a == b: return
        a = b
sh(f'w31ctl win-restore {pmw().id}; w31ctl desktop 1; app m w31-mines; app f w31-fileman'); ctl('fonts'); wait(lambda s: s['w31-mines'] and s['w31-fileman'] and s['w31-fileman'].w, 8); sh('w31ctl desktop 2; app t foot -T longe; sleep 1; w31ctl desktop 1'); settle()
s0 = st(); p0 = pids(); b0 = bar(); g0 = {w.app: (w.w, w.h) for w in s0.all}
check('comeca em 100%', zoom()[0] == 1, zoom())
def fits(): return all(w.x >= -1 and w.y >= 0 and w.x + w.w <= W + 1 and w.y + w.h <= H + 1 for w in st().all if w.app.startswith('w31-'))
# ---- pelos atalhos
key('meta_l-ctrl-equal'); settle(); check('Super+Ctrl+=: 125%', zoom()[0] == 1.25, zoom())
for z in (1.25, 1.5, 1.75, 2):
    if z > 1.25: key('meta_l-ctrl-equal'); settle()
    m = st()['w31-mines']; b = bar()
    check(f'{z:.0%}: Campo Minado, barra e janelas acompanham', zoom()[0] == z and abs(m.w - g0['w31-mines'][0] * z) <= 1 and abs(b[3] - b0[3] * z) <= 1 and abs(b[2] - b0[2] * z) < 16, (zoom(), m, b)); check(f'{z:.0%}: tudo inteiro na tela', fits(), st())
key('meta_l-ctrl-equal'); settle(); check('nao passa do que cabe no monitor', zoom()[0] == zoom()[1] == 2, zoom())
check('nenhum programa nosso reiniciou', pids() == p0, (p0, pids())); check('a janela do outro desktop ficou la', named('longe').desk == 2, st())
im = grab(); check('letras com bordas suaves', sum(1 for n, c in im.crop((b[0], b[1], W, b[1] + b[3])).getcolors(1 << 20) if c[0] == c[1] == c[2] and 20 < c[0] < 185) > 12)
key('meta_l-ctrl-minus'); settle(); check('Super+Ctrl+-: diminui', zoom()[0] == 1.75, zoom()); check('e fica gravado', re.search(r'^zoom *= *1.75', cfg('wm.ini'), re.M), cfg('wm.ini')[:80])
key('meta_l-ctrl-0'); settle(); s = st(); check('Super+Ctrl+0: original', zoom()[0] == 1 and all((w.w, w.h) == g0[w.app] for w in s.all if w.app in ('w31-mines', 'w31-control')) and bar()[2:] == b0[2:], (s, bar(), b0))
# ---- pelo menu do Program Manager
w = pmw(); sh(f'w31ctl win-focus {w.id}'); time.sleep(.3); key('alt-o', 'l'); settle(); check('Program Manager, Options, Larger Interface', zoom()[0] == 1.25, zoom()); sh(f'w31ctl win-focus {w.id}'); key('alt-o', 's'); settle(); check('Smaller Interface', zoom()[0] == 1, zoom())
# ---- pelo painel Fontes: a lista so mostra o que cabe
c = st()['w31-control']; sh(f'w31ctl win-focus {c.id}'); time.sleep(.3); key('alt-e', 'down', 'down', 'ret'); settle(); check('Painel, Fontes: escolher 150%', zoom()[0] == 1.5, (zoom(), st()))
im = grab(); ini('smooth-fonts', 0); time.sleep(.6); b = bar(); hard = sum(1 for n, c in grab().crop((b[0] + b[2] - 80, b[1] + 6, b[0] + b[2] - 10, b[1] + b[3] - 6)).getcolors(1 << 20)); check('sem suavizar: letras so em preto', hard <= 8, hard); ini('smooth-fonts', 1)
# ---- reiniciar a sessao do window manager mantem o tamanho
sh('w31ctl restart'); time.sleep(1.5); wait(lambda s: s.all, 5); check('guardado depois de reiniciar', zoom()[0] == 1.5 and named('longe').desk == 2, zoom())
# ---- em cada tamanho, os dialogos: a auditoria de textos (no finish) reclama se algum nao couber
for z in (1.25, 1.5, 1.75, 2):
    ini('zoom', z)
    for a in ('color', 'fonts', 'desktop', 'mouse', 'keyboard', 'shortcuts', 'sound', 'displays', 'power', 'datetime', 'intl', 'defapps', 'notifications', 'system', 'icons', 'sounds', 'printers', 'network'): sh(f'timeout 1.1 w31-control {a}') if False else None
    sh('for a in color fonts desktop mouse keyboard shortcuts sound; do timeout 1.6 w31-control $a & done; wait; for a in displays power datetime intl defapps notifications system; do timeout 1.6 w31-control $a & done; wait')
# ---- monitor com escala: desenhado nos pixels de verdade, sem borrar
ini('zoom', 1); settle(); o = sh("wlr-randr | head -1 | cut -d' ' -f1").strip()
sh(f'wlr-randr --output {o} --scale 1.5'); time.sleep(1.5); im = grab(); check('a tela inteira continua coberta', abs(im.size[0] - W) < 3 and abs(im.size[1] - H) < 3, im.size)
b = bar(); k = 1.5; t = im.crop((int(b[0] * k), int(b[1] * k), int((b[0] + b[2]) * k), int((b[1] + b[3]) * k)))
check('barra nitida em 150% de escala: a moldura preta tem pixels cheios', count(t, (0, 0, 0)) > t.size[0] * 1.4 and count(t, (192, 192, 192)) > t.size[0] * 6, (t.size, count(t, (0, 0, 0)), count(t, (192, 192, 192))))
p = pmw(); sh(f'w31ctl win-at {p.id} 41 67 501 351'); time.sleep(.6); im = grab(); p = pmw(); y = int((p.y - 10) * k); x0 = int((p.x + 5) * k); line = [im.getpixel((x0 + 200, yy)) for yy in range(int((p.y - 26) * k), int((p.y + 1) * k))]
check('moldura do Program Manager sem tons intermediarios', all(any(max(abs(a - b) for a, b in zip(c, q)) < 12 for q in ((0, 0, 0), (255, 255, 255), (192, 192, 192), (128, 128, 128), (0, 0, 128))) for c in line), line)
key('meta_l'); time.sleep(1); im = grab(); check('a tela de desktops tambem, e as miniaturas inteiras', count(im, (128, 128, 128)) > W * H * .1); shot('escala-overview'); key('esc'); time.sleep(.6)
sh(f'wlr-randr --output {o} --scale 1'); time.sleep(1.5); check('de volta a escala 1', bar()[2:] == b0[2:], (bar(), b0))
sh('killapps'); restore(); finish()
