#!/usr/bin/env python3
# Grava as cenas do video na VM 4, com mouse e teclado de verdade: [IDIOMA=en] FORMATO=h|v video/cenas.py [cena...]
# h: 1920x1080 (X); v: 1080x1920 (Instagram). Medidas em pixels logicos: a tela da VM esta em escala 2.
from cena import *
h = F == 'h'
CASA = 'env HOME=/home/dev/casa XDG_CONFIG_HOME=/home/dev/.config '
PM = (8, 26, 620, 420) if h else (5, 120, 530, 480)
def fecha():
    tecla('esc')
    b = bar()
    if b and b[1] > 2: arrasta(b[0] + 4, b[1] + 10, W - 38 - b[2] + 4, 9, t=.3) # a cena da barra a tirou do lugar
    sh('killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); rm -f ~/.config/w31/{colors,mines}.ini; w31-theme >/dev/null; w31ctl reload')
def app(u, cmd, quem, geo=None):
    sh(f'app {u} {cmd}'); w = janela(quem, 12); time.sleep(.5)
    if geo and w: sh(f'w31ctl win-at {w.id} %d %d %d %d' % geo)
    return w
fx = lambda g=None: sh('rm -rf ~/ff/sessionstore*') or app('fx', 'firefox --profile /home/dev/ff --no-remote http://localhost/', 'org.mozilla.firefox', g)
dos = lambda g=None: app('dos', 'foot -T MS-DOS bash --rcfile /home/dev/.dosrc', 'MS-DOS', g)
em = lambda g=None: app('em', 'emacs ' + diz('+70 /home/dev/casa/Projects', '/home/dev/casa/Projetos') + '/w31/src/mines/mines.c', 'emacs', g)
fm = lambda g=None: app('fm', CASA + 'w31-fileman /home/dev/casa/' + diz('Pictures', 'Fotos'), 'w31-fileman', g)
def digita(t, dt=.035):
    m = {' ': 'spc', '-': 'minus', '.': 'dot', '/': 'slash', '~': 'shift-grave_accent'}
    for c in t: tecla(m.get(c, c), dt=dt)
def progman(): # reaberto com os grupos como no comeco, e na frente
    a = janela('w31-progman').id; sh('pkill -KILL -x w31-progman; cp ~/progman.novo ~/.config/w31/progman.ini')
    until(lambda: any(v.app == 'w31-progman' and v.id != a for v in st().all), 10); time.sleep(.8); w = janela('w31-progman'); sh(f'w31ctl win-restore {w.id}; w31ctl win-focus {w.id}; w31ctl win-at {w.id} %d %d %d %d' % PM); time.sleep(.5)
    w = janela('w31-progman'); assert 'f' in w.fl and 'm' not in w.fl, w; return w

def programas():
    fecha(); fx((40, 40, 700, 430) if h else (15, 120, 505, 480)); sh('killapps; rm -rf ~/ff/sessionstore*'); w = progman(); tecla(*diz(('alt-w', 'a'), ('alt-j', 'o'))); time.sleep(.4); raw(W * .62, H * .55)
    def f():
        time.sleep(.35); clica(w.x + 285, w.y + w.h - 46, 2); time.sleep(.75)     # o grupo Internet
        clica(w.x + 90 + 45, w.y + 20 + 130 + 44, 2); time.sleep(.3); ev('corta'); janela('org.mozilla.firefox', 10); ev('volta'); time.sleep(1.9)
    return f
def apps():
    fecha(); fx((20, 30, 560, 380) if h else (15, 120, 480, 330)); em((300, 60, 560, 380) if h else (40, 215, 480, 330)); dos((190, 110, 600, 330) if h else (25, 305, 490, 340)); time.sleep(1); raw(W * .7, H * .8)
    def f(): time.sleep(.2); digita('fastfetch'); tecla('ret'); time.sleep(1.2); tecla('meta_l-t'); time.sleep(1.7); tecla('meta_l-m'); time.sleep(1.6)
    return f
def minimiza():
    fecha(); a = fx((40, 40, 560, 370) if h else (15, 290, 470, 260)); b = dos((330, 120, 600, 320) if h else (35, 400, 490, 240)); time.sleep(.8); raw(W * .6, H * .75)
    def f():
        s = {v.id: v for v in st().wins}; x, y = s[b.id], s[a.id]; time.sleep(.2)
        clica(x.x + x.w - 28, x.y - 9); time.sleep(.75); clica(y.x + y.w - 28, y.y - 9); time.sleep(1); 
        clica(189, H - 40, 2); time.sleep(1.3)
    return f
def desktops():
    fecha(); fx((40, 40, 860, 430) if h else (15, 120, 505, 520)); sh('w31ctl desktop 2'); em((20, 40, 560, 400) if h else (15, 120, 500, 330)); dos((380, 130, 560, 320) if h else (30, 310, 490, 330)); digita('fastfetch'); tecla('ret')
    sh('w31ctl desktop 3'); fm((60, 40, 800, 420) if h else (15, 120, 505, 500)); time.sleep(.5); tecla('ctrl-3'); sh('w31ctl desktop 4'); app('ct', 'w31-control', 'w31-control', (60, 60, 536, 340) if h else (4, 120, 530, 350)); app('mi', 'w31-mines', 'w31-mines', (680, 90, 1, 1) if h else (300, 400, 1, 1))
    sh('w31ctl desktop 1'); time.sleep(1.5); raw(W * .6, H * .7)
    def f():
        time.sleep(.35)
        for _ in range(3): tecla('meta_l-pgdn'); time.sleep(.62)
        tecla('meta_l'); time.sleep(1.1); vai(W * .25, H * .4, .6); time.sleep(.4); vai(W * .7, H * .4, .6); time.sleep(.5); clica(W * .2, H * .3, t=.6); time.sleep(1)
    return f
def arquivos():
    fecha(); w = fm((60, 26, 840, 420) if h else (12, 130, 516, 520)); time.sleep(.6); tecla('ctrl-1'); time.sleep(.3); w = janela('w31-fileman'); raw(W * .5, H * .8)
    def g():
        time.sleep(.5); tecla('ctrl-3'); time.sleep(.6)
        if not h: arrasta(w.x + 223, w.y + 300, w.x + 130, w.y + 300, .4); time.sleep(.5)
        i = lambda c, l: (w.x + (285 if h else 192) + c * 96, w.y + 105 + l * 100); clica(*i(2, 0)); time.sleep(.3); clica(*i(1, 1)); time.sleep(.3); tecla('ctrl-a'); time.sleep(.5)
        if h: tecla('f2')
        time.sleep(1.3)
    return g
def cores():
    fecha(); progman(); a = fm((330, 60, 600, 390) if h else (30, 300, 500, 350)); time.sleep(.4); tecla('ctrl-3'); c = app('ct', 'w31-control color', 'w31-control', (590, 24, 340, 418) if h else (100, 190, 340, 418)); time.sleep(.5); raw(W * .5, H * .7)
    def g():
        w = janela('w31-control'); ap = (w.x + 282, w.y + 393); time.sleep(.2); clica(w.x + 150, w.y + 44); time.sleep(.35); tecla('down', 'down', 'ret', dt=.09); time.sleep(.1); clica(*ap); time.sleep(.9)
        for n in (1, 4, 2, 1): clica(w.x + 150, w.y + 44, t=.25); tecla(*['down'] * n, 'ret', dt=.05); clica(*ap, t=.25); time.sleep(.75)
    return g
def barra():
    fecha(); fx((40, 60, 620, 380) if h else (15, 190, 505, 440)); time.sleep(.6); b = bar(); raw(b[0] + 60, b[1] + 160)
    def g():
        time.sleep(.2); b = bar(); arrasta(b[0] + 4, b[1] + 10, *((330, 250) if h else (150, 400)), t=.7); time.sleep(.3); sh('notify-send ' + diz('-a Kitchen "Coffee is ready" "Grab it before it gets cold."', '-a Cozinha "O café ficou pronto" "Vá buscar antes que esfrie."')); time.sleep(.1); ev('aviso'); time.sleep(1.1)
        for _ in range(4): ev('volume'); tecla('volumedown', dt=.16)
        time.sleep(1.1)
    return g
def minas():
    fecha(); w = app('mi', 'env W31_MINES_SEED=7 w31-mines', 'w31-mines', (403, 150, 1, 1) if h else (193, 250, 1, 1)); w = janela('w31-mines'); raw(w.x + 77, w.y + 200)
    m = eval(sh('''python3 - <<'P'
import ctypes; c = ctypes.CDLL(None); c.random.restype = ctypes.c_long; c.srandom(7); m = set()
while len(m) < 10:
    i = c.random() % 8; j = c.random() % 8
    if (i, j) in m or (abs(i) < 2 and abs(j) < 2): continue
    m.add((i, j))
print(m)
P''')); viz = lambda x, y: [(a, b) for a in range(max(0, x - 1), min(8, x + 2)) for b in range(max(0, y - 1), min(8, y + 2))]
    def g():
        vistos = set(); 
        def at(i, j, b='left'): vai(w.x + 21 + i * 16, w.y + 90 + j * 16, .07); ev('clique'); aperta(True, b); time.sleep(.03); aperta(False, b); time.sleep(.05)
        def abre(p):
            t = [p]
            while t:
                c = t.pop()
                if c not in vistos: vistos.add(c); t += [] if m & set(viz(*c)) else viz(*c)
        time.sleep(.3); clica(w.x + 21, w.y + 90, t=.4); abre((0, 0)); time.sleep(.25)
        for i, j in sorted(m)[:3]: at(i, j, 'right')
        for y in range(8):
            for x in range(8):
                if (x, y) not in m | vistos: at(x, y); abre((x, y))
        ev('vitoria'); time.sleep(2)
    return g
def abre(): # o cartao de abertura vai por cima, na montagem
    fecha(); progman(); fm((420, 60, 520, 330) if h else (60, 480, 470, 330)); tecla('ctrl-3'); fx((250, 190, 520, 320) if h else (15, 330, 420, 300)); app('mi', 'w31-mines', 'w31-mines', (790, 330, 1, 1) if h else (370, 250, 1, 1)); raw(W - 2, H - 2)
    return lambda: time.sleep(4.5)
def letreiro():
    fecha(); raw(W * .7, H * .8)
    def g(): sh("app sv w31-saver --test saver.name=marquee marquee.speed=10 marquee.size=3 'marquee.text=" + diz('Be right back!', 'Já volto!') + "'"); time.sleep(5)
    return g
def linhas():
    fecha(); raw(W * .7, H * .8)
    def g(): time.sleep(.1); sh('app sv w31-saver --test saver.name=lines'); time.sleep(3.6)
    return g
CENAS = dict(abre=abre, letreiro=letreiro, programas=programas, apps=apps, minimiza=minimiza, desktops=desktops, arquivos=arquivos, cores=cores, barra=barra, minas=minas, linhas=linhas)
if __name__ == '__main__':
    for n in ARGS[1:] or CENAS: grava(n, CENAS[n]()); sh('w31-saver --stop >/dev/null 2>&1')
