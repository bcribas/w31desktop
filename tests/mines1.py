# Campo Minado na tela: partida inteira ganha pelo mouse, recorde, niveis, tamanhos, menus, derrota
from lib import *
CELL, GX, GY, MB = 16, 13, 36 + 26, 20
backup(); sh('rm -f ~/.config/w31/mines.ini; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman)')
def play(seed=7): global w; sh(f'app m env W31_MINES_SEED={seed} w31-mines'); w = wait(lambda s: s['w31-mines'] and s['w31-mines'].w, 5)['w31-mines']; time.sleep(.5); return w
def at(i, j, b='left', z=1): click(w.x + (GX + i * CELL + 8) * z, w.y + MB + (GY + j * CELL + 8) * z, b)
def field(seed, W, H, N, x, y): # as mesmas contas do jogo, com o mesmo random() da VM
    return eval(sh(f'''python3 - <<'P'
import ctypes; c = ctypes.CDLL(None); c.random.restype = ctypes.c_long; c.srandom({seed}); m = set()
while len(m) < {N}:
    i = c.random() % {W}; j = c.random() % {H}
    if (i, j) in m or (abs(i - {x}) < 2 and abs(j - {y}) < 2): continue
    m.add((i, j))
print(m)
P'''))
play(); check('abre pequeno, como o de 1992', w and w.w == 154 and w.title == 'Minefield', w); shot('minas'); m = field(7, 8, 8, 10, 0, 0); at(0, 0); a = grab()
i, j = sorted(m)[0]; at(i, j, 'right'); time.sleep(.2); shot('minas2'); im = grab(); X, Y = w.x + GX + i * CELL, w.y + MB + GY + j * CELL; check('bandeira', count(im, (255, 0, 0), (X, Y, X + 16, Y + 16)) > 10); at(i, j, 'right'); at(i, j, 'right')
near = lambda x, y: [(a, b) for a in range(max(0, x - 1), min(8, x + 2)) for b in range(max(0, y - 1), min(8, y + 2))]
seen = set()
def opens(x, y): # o que um toque abre: depois da vitoria nao pode haver mais toques, que cairiam no dialogo
    t = [(x, y)]
    while t:
        c = t.pop()
        if c in seen: continue
        seen.add(c); t += [] if m & set(near(*c)) else near(*c)
opens(0, 0)
for y in range(8):
    for x in range(8):
        if (x, y) not in m | seen: at(x, y); opens(x, y)
time.sleep(.5); shot('minas-venceu'); d = st().focus; check('vencer pede o nome', d and d.title == 'Best Time', st()); key('ctrl-a'); typ('Fulano'); key('ret'); time.sleep(.4); shot('minas-recordes'); check('guarda o recorde', re.search(r'best0 = \d+ Fulano', cfg('mines.ini')), cfg('mines.ini')); key('esc'); time.sleep(.3)
key('f2'); time.sleep(.2); key('alt-g'); time.sleep(.3); shot('minas-menu'); key('i'); time.sleep(.5); w = st()['w31-mines']; check('Intermediario aumenta a janela', w.w == 16 * 16 + 26, w); key('alt-g', 'e'); time.sleep(.5); w = st()['w31-mines']; check('Experiente', w.w == 30 * 16 + 26, w); shot('minas-experiente')
key('alt-g', 'z'); time.sleep(.6); w2 = st()['w31-mines']; check('dobro do tamanho', w2.w == 2 * w.w, (w, w2)); shot('minas-dobro'); key('alt-g', 'z'); time.sleep(.4)
key('alt-g', 'c'); time.sleep(.5); shot('minas-pers'); key('alt-w', 'ctrl-a', '9', 'alt-h', 'ctrl-a', '9', '9', 'alt-m', 'ctrl-a', '5', 'ret'); time.sleep(.5); w = st()['w31-mines']; check('personalizado, dentro dos limites', w.w == 9 * 16 + 26 and 'custom = 9 24 5' in cfg('mines.ini'), (w, cfg('mines.ini')))
key('alt-f4'); wait(lambda s: not s['w31-mines']); play(3); check('lembra do nivel', w.w == 9 * 16 + 26, w); key('alt-g', 'b'); time.sleep(.4); w = st()['w31-mines']; key('alt-f4'); wait(lambda s: not s['w31-mines'])
play(3); m = field(3, 8, 8, 10, 4, 4); at(4, 4); i, j = sorted(m)[0]
import threading
threading.Timer(.8, lambda: at(i, j)).start(); h = heard('sleep 1.5', 2.5); check('explode com som', h == ['boom.wav'], h); shot('minas-perdeu'); im = grab(); X, Y = w.x + GX + i * CELL, w.y + MB + GY + j * CELL; check('a que estourou fica vermelha', count(im, (255, 0, 0), (X, Y, X + 16, Y + 16)) > 60)
click(w.x + w.w // 2, w.y + MB + 26); time.sleep(.3); check('a carinha recomeca', count(grab(), (255, 0, 0), (X, Y, X + 16, Y + 16)) == 0); key('f1'); time.sleep(.4); shot('minas-ajuda'); key('ret'); key('alt-f4'); check('fecha', not wait(lambda s: not s['w31-mines'])['w31-mines'])
g = sh("grep -A40 'name = Games' ~/.config/w31/progman.ini | grep -m1 w31-mines"); check('esta no grupo Jogos', 'w31-mines' in g, g); restore(); finish()
