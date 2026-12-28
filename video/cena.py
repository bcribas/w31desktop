# O que as cenas usam: a VM do video, o mouse que anda como o de gente, e a gravacao
import json, os, sys, time
os.environ.setdefault('W31VM', '4'); F = os.environ.get('FORMATO', 'h'); OUT = os.path.dirname(os.path.abspath(__file__)) + '/bruto/' + F
EN = os.environ.get('IDIOMA') == 'en'; OUT += '-en' if EN else '' # IDIOMA=en: a interface e os textos em ingles
def diz(en, pt): return en if EN else pt
ARGS = sys.argv[:]; sys.argv[0] = 'pm-video.py'; sys.path.insert(0, os.path.dirname(OUT) + '/../../tests')
import lib
from lib import *
W, H = lib.W, lib.H = (960, 540) if F == 'h' else (540, 960)
pos = [W * .5, H * .6]; T0 = 0; evs = []
def ev(nome): evs.append((round(time.time() - T0, 3), nome))
def raw(x, y): qmp.q('input-send-event', events=[{'type': 'abs', 'data': {'axis': a, 'value': int((v + .5) * 32768 / m)}} for a, v, m in (('x', x, W), ('y', y, H))]); pos[:] = [x, y]
def vai(x, y, t=None): # acelera e freia
    x0, y0 = pos; d = ((x - x0) ** 2 + (y - y0) ** 2) ** .5; t = t or .22 + d / 1500; a = time.time()
    while True:
        k = min(1, (time.time() - a) / t); e = k ** 3 * (10 - 15 * k + 6 * k * k); raw(x0 + (x - x0) * e, y0 + (y - y0) * e)
        if k == 1: return
        time.sleep(.007)
def aperta(d, b='left'): qmp.q('input-send-event', events=[{'type': 'btn', 'data': {'button': b, 'down': d}}])
def clica(x=None, y=None, n=1, t=None, b='left'):
    if x is not None: vai(x, y, t); time.sleep(.07)
    for _ in range(n): ev('clique'); aperta(True, b); time.sleep(.045); aperta(False, b); time.sleep(.05)
def arrasta(x, y, x2, y2, t=None): vai(x, y); time.sleep(.08); ev('clique'); aperta(True); time.sleep(.08); vai(x2, y2, t); time.sleep(.08); aperta(False)
def tecla(*k, dt=.12):
    for q in k:
        ev('tecla'); p = q.split('-')
        for x in p: qmp.q('input-send-event', events=[{'type': 'key', 'data': {'down': True, 'key': {'type': 'qcode', 'data': x}}}])
        time.sleep(.03)
        for x in reversed(p): qmp.q('input-send-event', events=[{'type': 'key', 'data': {'down': False, 'key': {'type': 'qcode', 'data': x}}}])
        time.sleep(dt)
def poe(app, x, y, w, h): i = next(v for v in st().all if app in (v.app, v.title, v.id)); sh(f'w31ctl win-at {i.id} {x} {y} {w} {h}')
def janela(app, t=8): return wait(lambda s: any(app in (v.app, v.title) and v.w for v in s.all), t) and next((v for v in st().all if app in (v.app, v.title)), None)
def grava(nome, fn): # um clarao marca o instante zero: e' por ele que o som e o corte se acertam
    global T0; os.makedirs(OUT, exist_ok=True)
    sh('pkill -KILL -x wf-recorder; rm -f ~/v/cena.mkv; (setsid timeout -k 2 -s INT 45 wf-recorder -y -D -c utvideo -x gbrp -r 60 -f ~/v/cena.mkv >~/v/cena.log 2>&1 &)'); time.sleep(1)
    T0 = time.time(); evs.clear(); sh('w31ctl flash'); time.sleep(1.05); ev('inicio')
    try: fn(); ev('fim'); time.sleep(.35)
    finally: sh('pkill -INT -x wf-recorder; for i in $(seq 40); do pgrep -x wf-recorder >/dev/null || break; sleep .1; done')
    with open(f'{OUT}/{nome}.mkv', 'wb') as f: subprocess.run(SSH + ['cat ~/v/cena.mkv; rm -f ~/v/cena.mkv'], stdout=f)
    json.dump(evs, open(f'{OUT}/{nome}.json', 'w')); print(nome, f'{evs[-1][0] - evs[0][0]:.1f}s', os.path.getsize(f'{OUT}/{nome}.mkv') >> 20, 'MB', flush=True)
