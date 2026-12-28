# Animacoes: desktop que desliza, janela que cresce ate o lugar novo, tela de desktops que se afasta. No fim, tudo igual a sem animacao.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
backup(); sh('killapps; rm -f ~/.config/w31/wm.ini; w31ctl reload; w31ctl win-minimize $(idof w31-progman); w31ctl desktop 1; app a foot -T um'); wait(lambda s: named('um', s) and named('um', s).w, 6)
sh('w31ctl desktop 2; app b foot -T dois'); wait(lambda s: named('dois', s) and named('dois', s).w, 6)
NAVY, GREEN = (0, 0, 128), (0, 128, 128)
def put(): sh(f"w31ctl desktop 1; w31ctl win-at {named('um').id} 300 200 600 400; w31ctl win-at {named('dois').id} 300 200 600 400; w31ctl win-focus {named('um').id}"); time.sleep(.5)
def bars(im, y): # trechos azuis (barra de titulo) nesta linha: [(inicio, fim)]
    out, a = [], None
    for x in range(W):
        n = im.getpixel((x, y)) == NAVY
        if n and a is None: a = x
        if not n and a is not None:
            if x - a > 15: out.append((a, x))
            a = None
    return out + ([(a, W)] if a is not None and W - a > 15 else [])
def still(): # espera a tela parar
    a = grab().tobytes()
    for _ in range(40):
        time.sleep(.25); b = grab().tobytes()
        if a == b: return
        a = b
# ---- sem animacao: o resultado de cada acao
acoes = [('maximizar', 'meta_l-up', 'meta_l-down'), ('metade esquerda', 'meta_l-left', None), ('metade direita', 'meta_l-right', None), ('quarto', 'meta_l-ctrl-k', None), ('restaurar', 'meta_l-down', None), ('lado a lado', 'meta_l-t', 'meta_l-z')]
def geo(): w = named('um'); return (w.x, w.y, w.w, w.h, w.fl)
ini('animation', 'off'); put(); sem = {}
for n, k, depois in acoes:
    key(k); time.sleep(.6); sem[n] = (geo(), grab().crop((0, 30, W, H)).tobytes())
    if depois: key(depois); time.sleep(.6)
t = time.time(); key('meta_l-pgdn'); im = grab(); check('desligada: o desktop troca de uma vez', bars(im, 183) and bars(im, 183)[0][0] < 330, bars(im, 183))
# ---- lenta de proposito: no meio do caminho
ini('animation', 3000); put(); still()
key('meta_l-pgdn'); time.sleep(.4); im = grab(); b = bars(im, 183); check('trocar de desktop: a janela de um sai e a do outro entra', st().cur == 2 and len(b) >= 1 and b[-1][0] > 340, b)
check('o foco ja e\' do desktop novo', st().focus and st().focus.title == 'dois', st())
still(); b = bars(grab(), 183); check('e chega ao lugar certo', len(b) == 1 and 315 < b[0][0] < 325, b)
key('meta_l-pgup'); time.sleep(.2); key('meta_l-pgdn'); time.sleep(.1); s = st(); still(); b = bars(grab(), 183); check('voltar no meio do caminho', s.cur == 2 and len(b) == 1 and 315 < b[0][0] < 325, (s, b))
for _ in range(3): key('meta_l-pgup', 'meta_l-pgdn')
key('meta_l-1'); s = wait(lambda s: s.cur == 1, 2); still(); check('varias trocas seguidas terminam no ultimo pedido', s.cur == 1 and len(bars(grab(), 183)) == 1, s)
put(); still(); key('meta_l-up'); time.sleep(.15); im = grab(); tops = [y for y in range(30, 330, 1) if bars(im, y)]
check('maximizar: a barra de titulo esta a caminho', 'M' in named('um').fl and tops and 20 < tops[0] < 185, tops[:3]); check('e a janela ainda nao cobre a tela', im.getpixel((W - 20, H - 40)) == GREEN)
still(); check('no fim cobre', im and grab().getpixel((W - 20, H - 40)) != GREEN)
key('meta_l-down'); still(); check('restaurar devolve o lugar', geo()[:4] == (300, 200, 600, 400), geo())
def over(im): return count(im, (128, 128, 128)) / W / H
key('meta_l'); time.sleep(.2); a = over(grab()); still(); im = grab(); z = over(im); check('a tela de desktops se afasta aos poucos', 0 < a < z * .9 and z > .15, (a, z))
key('ret'); time.sleep(.15); c = over(grab()); check('ao escolher, volta aproximando', c > 0, c); still(); check('e some no fim', over(grab()) < .05 and len(bars(grab(), 183)) == 1)
ini('animation', 5000); put(); move(1000, 300); key('meta_l'); time.sleep(.4); click(1000, 300); s = st(); check('clicar com a camera andando: vale o que se ve (desktop 1), nao o que vai ficar ali (o 2)', s.cur == 1, s)
ini('animation', 3000); still(); check('e fecha', over(grab()) < .05)
key('meta_l'); time.sleep(.3); key('esc'); time.sleep(.2); key('meta_l'); still(); check('fechar e abrir no meio nao se perde', over(grab()) > .15); key('esc'); still(); check('fechou', over(grab()) < .05)
key('meta_l'); time.sleep(.2); key('meta_l-2'); s = st(); key('esc'); still(); key('meta_l-1'); still()
# ---- na velocidade normal, o fim e' identico ao sem animacao
ini('animation', 'normal'); put()
for n, k, depois in acoes:
    key(k); time.sleep(1); g, p = geo(), grab().crop((0, 30, W, H)).tobytes(); check(f'{n}: termina igual ao sem animacao', g == sem[n][0] and p == sem[n][1], (g, sem[n][0], p == sem[n][1]))
    if depois: key(depois); time.sleep(1)
sh('pkill -x foot'); restore(); finish()
