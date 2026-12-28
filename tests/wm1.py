# Janelas: mover, redimensionar, botoes, icones, menu, teclado.
from lib import *
sh('killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); app foot foot -W 80x24; waitwin 1; sleep .4; app xterm xterm; waitwin 2; sleep .5')
s = st(); check('duas janelas', len(s.wins) == 2, s); check('a nova fica ativa', s.focus and s.focus.app == 'XTerm', s)
x = s['XTerm']; T = x.y - 12
drag(x.x + 150, T, x.x + 450, T + 200); n = st()['XTerm']
check('arrastar o titulo move', (n.x, n.y) == (x.x + 300, x.y + 200), (x, n))
f0 = s['foot']; click(f0.x + 200, f0.y - 12); check('clique no titulo ativa', st().focus.app == 'foot', st())
click(n.x + 200, n.y + 200); check('clique dentro ativa', st().focus.app == 'XTerm', st())
f0 = st()['foot']; click(f0.x + 100, f0.y - 12)
drag(f0.x + f0.w + 2, f0.y + f0.h + 2, f0.x + f0.w + 122, f0.y + f0.h + 82); f1 = st()['foot']
check('canto redimensiona', abs(f1.w - f0.w - 120) < 12 and abs(f1.h - f0.h - 80) < 20 and (f1.x, f1.y) == (f0.x, f0.y), (f0, f1))
key('esc'); f0 = f1
move(f0.x - 3, f0.y + 200); time.sleep(.1); shot('cursor')
drag(f0.x + 250, f0.y - 12, f0.x + 350, f0.y + 38); f0 = st()['foot']
drag(f0.x - 3, f0.y + 200, f0.x + 60, f0.y + 200); f1 = st()['foot']
check('borda esquerda redimensiona e a direita fica parada', f1.w < f0.w - 40 and f1.x + f1.w == f0.x + f0.w, (f0, f1))
f = f1; click(f.x + f.w - 9, f.y - 11); m = st()['foot']
check('botao maximizar', 'M' in m.fl and (m.x, m.y, m.w) == (0, 19, 1600) and m.h == 981, m); shot('maximizada')
dbl(700, 9); r = st()['foot']; check('duplo clique no titulo restaura', 'M' not in r.fl and abs(r.w - f.w) < 12 and (r.x, r.y) == (f.x, f.y), (f, r))
click(r.x + r.w - 28, r.y - 11); m = st()['foot']; check('botao minimizar', 'm' in m.fl, m); shot('icone')
click(m.x + 38, m.y + 20); time.sleep(.5); shot('menu-icone'); key('esc')
drag(m.x + 38, m.y + 20, m.x + 438, m.y - 180); i = st()['foot']; check('icone arrasta', (i.x, i.y) == (m.x + 400, m.y - 200) and 'm' in i.fl, (m, i))
dbl(i.x + 38, i.y + 20); r2 = st()['foot']; check('duplo clique no icone restaura', 'm' not in r2.fl and (r2.x, r2.y) == (r.x, r.y) and 'f' in r2.fl, r2)
click(r2.x + 6, r2.y - 11); time.sleep(.5); shot('menu-controle'); key('n'); check('menu: letra N minimiza', 'm' in st()['foot'].fl, st())
sh('w31ctl win-restore $(idof foot)'); r = st()['foot']
key('alt-spc'); time.sleep(.2); key('down', 'down', 'ret'); key(*['right'] * 5, 'down', 'ret') # Restaurar esta cinza: 2a posicao = Mover
n = st()['foot']; check('menu > Mover pelo teclado', (n.x, n.y) == (r.x + 50, r.y + 10), (r, n))
key('alt-f8', *['right'] * 4, 'ret'); n2 = st()['foot']; check('Alt+F8 redimensiona', abs(n2.w - n.w - 40) < 12, (n, n2))
key('alt-f7', *['right'] * 4, 'esc'); check('Esc cancela', st()['foot'].x == n2.x, st())
key('meta_l-left'); t = st()['foot']; check('Super+esquerda encosta', (t.x, t.y) == (5, 24) and t.w <= 790 and t.w > 770, t)
key('meta_l-right'); t = st()['foot']; check('Super+direita encosta', t.x == 805, t); shot('encostada')
key('meta_l-down'); t = st()['foot']; check('Super+baixo, da metade: o quarto de baixo', t.x == 805 and t.y > 500, t); key('meta_l-down'); t = st()['foot']; check('Super+baixo de novo restaura', (t.x, t.y) == (n2.x, n2.y) and abs(t.w - n2.w) < 12, (n2, t))
qmp.key('meta_l', True); drag(t.x + 200, t.y + 200, t.x + 260, t.y + 230); qmp.key('meta_l', False); time.sleep(.2)
t2 = st()['foot']; check('Super+arrastar move, sem abrir o overview', (t2.x, t2.y) == (t.x + 60, t.y + 30), (t, t2)); shot('super-move')
x = st()['XTerm']; sh('w31ctl win-focus $(idof XTerm)'); dbl(x.x + 6, x.y - 11); s = wait(lambda s: len(s.wins) == 1); check('duplo clique na caixa fecha', s['XTerm'] is None, s)
key('alt-f4'); s = wait(lambda s: not s.wins); check('Alt+F4 fecha', not s.wins, s)
finish()
