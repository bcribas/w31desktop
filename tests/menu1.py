# Menus, listas e a caixa de controle com o mouse: abrir, fechar clicando fora ou de novo no mesmo lugar, e o duplo clique que fecha a janela.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
sh('app ctl w31-control fonts; app m w31-mines; sleep 1.2')
backup()
s = wait(lambda s: s['w31-mines'] and s['w31-mines'].w and s['w31-control'] and s['w31-control'].w, 6)
m = s['w31-mines']; c = s['w31-control']
sh(f'w31ctl win-at {m.id} 1200 300 {m.w} {m.h}; w31ctl win-at {c.id} 300 200 {c.w} {c.h}'); time.sleep(.4)
s = st(); m = s['w31-mines']; c = s['w31-control']
def area(w, x, y, ww, hh): return (w.x + x, w.y + y, w.x + x + ww, w.y + y + hh)
def opened(box, base): return grab().crop(box).tobytes() != base
# ---- menu Jogo do Campo Minado
click(m.x + 100, m.y + 120, 'middle'); move(1500, 900); time.sleep(.3)
box = area(m, 4, 24, 110, 60); base = grab().crop(box).tobytes()
def game(): return opened(box, base)
check('fechado no comeco', not game())
click(m.x + 25, m.y + 9); check('clicar em Game abre o menu', game())
click(m.x + 25, m.y + 9); check('clicar em Game de novo fecha', not game())
click(m.x + 25, m.y + 9); check('e mais uma vez abre', game())
click(m.x + 75, m.y + 9); time.sleep(.2); check('clicar em Help troca de menu', game()); time.sleep(.6); click(m.x + 75, m.y + 9); check('e clicar nele de novo fecha', not game())
click(m.x + 25, m.y + 9); click(1450, 850); check('clicar no fundo da tela fecha', not game())
click(m.x + 25, m.y + 9); click(m.x + 60, m.y - 12); check('clicar na barra de titulo fecha', not game())
click(m.x + 25, m.y + 9); click(c.x + 200, c.y + 5); check('clicar em outra janela fecha', not game())
click(m.x + 25, m.y + 9); key('esc'); check('Esc continua fechando', not game())
click(m.x + 25, m.y + 9); click(m.x + 2, m.y + 120); check('clicar na propria janela, fora do menu, fecha', not game())
# ---- lista (combo) do dialogo Fontes
sh(f'w31ctl win-focus {c.id}'); time.sleep(.4); move(1500, 900)
cx, cy = c.x + 180 + 150, c.y + 298 + 11
lst = (c.x + 182, c.y + 322, c.x + 320, c.y + 350); cb = grab().crop(lst).tobytes()
def combo(): move(1500, 900); time.sleep(.2); return grab().crop(lst).tobytes() != cb
click(cx, cy); check('a seta abre a lista', combo())
click(cx, cy); check('a seta de novo fecha a lista', not combo())
click(cx, cy); click(c.x + 400, c.y + 200); check('clicar no dialogo, fora da lista, fecha', not combo())
click(cx, cy); click(1450, 850); check('clicar no fundo fecha a lista', not combo())
click(cx, cy); click(c.x + 250, c.y - 12); check('clicar no titulo da janela fecha a lista', not combo())
click(cx, cy); key('down', 'ret'); check('escolher com o teclado continua valendo', not combo())
# ---- menus da barra de atalhos
b = bar(); below = (b[0], b[1] + b[3] + 4, b[0] + 100, b[1] + b[3] + 60); move(1500, 900); time.sleep(.2); bb = grab().crop(below).tobytes()
def bmenu(): return grab().crop(below).tobytes() != bb
click(b[0] + 20, b[1] + 10, 'right'); check('botao direito na barra abre o menu', bmenu())
click(b[0] + 20, b[1] + 10); check('clicar na barra fecha', until(lambda: not bmenu(), 3))
sh('systemctl --user stop app-t 2>/dev/null; pkill -x ptyxis; pkill -x foot')
# ---- caixa de controle: fecha com dois cliques, tambem tortos
def foot():
    sh('app t foot'); w = wait(lambda s: s['foot'] and s['foot'].w, 6)['foot']; sh(f'w31ctl win-at {w.id} 400 300 500 300'); time.sleep(.5); return st()['foot']
def two(w, x1, y1, x2, y2, gap=.05):
    move(w.x + x1, w.y + y1); qmp.btn(True); qmp.btn(False); time.sleep(gap); move(w.x + x2, w.y + y2); qmp.btn(True); qmp.btn(False)
    return not wait(lambda s: not s['foot'], 2)['foot']
# a caixa: 18x18 pontos, em cima e a esquerda do conteudo; a borda tem 4 pontos
for nome, p in (('no meio', (9, -10, 9, -10)), ('no canto de cima', (1, -18, 1, -18)), ('no canto de baixo', (17, -2, 17, -2)), ('na borda que encosta nela', (-2, -10, -2, -10)),
                ('com a mao tremendo', (9, -10, 13, -6)), ('o segundo caindo no menu que abriu', (9, -4, 9, 3)), ('o segundo caindo no titulo', (15, -10, 21, -10)), ('devagar', (9, -10, 9, -10, .3))):
    w = foot(); check('duplo clique ' + nome + ' fecha', two(w, *p), p); sh('pkill -x foot')
w = foot(); click(w.x + 9, w.y - 10); time.sleep(.7); check('um clique so abre o menu e nao fecha', bool(st()['foot'])); click(w.x + 9, w.y - 10); time.sleep(.3); check('dois cliques bem separados tambem nao', bool(st()['foot']))
click(w.x + 200, w.y + 100); two(w, 9, -10, 60, 60); check('segundo clique longe nao fecha', bool(st()['foot']))
sh('pkill -x foot; systemctl --user stop app-m app-ctl')
# ---- fechar com duplo clique no - nao pode atrapalhar o clique seguinte (a soltura dele se perdia)
for n in range(3):
    sh('w31ctl desktop 1; app fica foot -T fica; app sai foot -T sai'); wait(lambda s: named('fica', s) and named('sai', s) and named('sai', s).w and named('fica', s).w, 6); sh(f"w31ctl win-at {named('fica').id} 700 500 500 300; w31ctl win-at {named('sai').id} 100 100 400 200"); time.sleep(.6)
    w = named('sai'); move(w.x + 8, w.y - 10); qmp.btn(True); qmp.btn(False); time.sleep(.1); qmp.btn(True); time.sleep((0, .3, .6)[n]); qmp.btn(False); s = wait(lambda s: not named('sai', s), 3); check(f'duplo clique no - fecha ({n + 1})', not named('sai', s), s)
    w = named('fica'); click(w.x + w.w - 8, w.y - 10); s = wait(lambda s: 'M' in named('fica', s).fl, 2); check(f'e o primeiro clique depois ja vale ({n + 1})', 'M' in named('fica', s).fl, s); sh('pkill -x foot'); time.sleep(.4)
restore(); finish()
