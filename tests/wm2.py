# Teclado, menus, lista de tarefas, desktops dinamicos, overview e reinicio do WM.
from lib import *
sh('killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); for a in a b c; do app $a foot -a $a -T "janela $a"; waitwin $(( $(nwin) + 1 )); done; sleep .3')
s = st(); check('tres janelas', len(s.wins) == 3 and s.focus.app == 'c', s)
key('alt-tab'); check('Alt+Tab volta para a anterior', st().focus.app == 'b', st())
key('alt-tab'); check('Alt+Tab alterna entre as duas ultimas', st().focus.app == 'c', st())
qmp.key('alt', True); key('tab', 'tab'); shot('alt-tab'); qmp.key('alt', False); time.sleep(.2)
check('Alt+Tab+Tab vai duas para tras', st().focus.app == 'a', st())
key('alt-esc'); check('Alt+Esc passa para a proxima', st().focus.app == 'c', st())
key('ctrl-esc'); time.sleep(.2); shot('tarefas'); key('down', 'ret'); check('lista de tarefas troca', st().focus.app == 'b', st())
s = st(); check('um desktop com janelas mais um vazio', (s.cur, s.n) == (1, 2), s)
key('meta_l-shift-pgdn'); s = st(); check('levar janela cria outro vazio', (s.cur, s.n, s['b'].desk) == (2, 3, 2) and s.focus.app == 'b', s); shot('aviso')
key('meta_l-shift-pgdn'); s = st(); check('desktop vazio do meio some', (s.cur, s.n, s['b'].desk) == (2, 3, 2), s)
key('meta_l-pgup'); s = st(); check('Super+PgUp', s.cur == 1 and s.focus.app in 'ac', s)
key('meta_l-2'); check('Super+2', st().cur == 2, st()); key('meta_l-grave_accent'); check('Super+` volta', st().cur == 1, st())
key('meta_l'); time.sleep(.5); shot('overview3')
key('right', 'ret'); check('overview: seta e Enter', st().cur == 2, st())
key('meta_l'); key('esc'); check('overview: Esc nao troca', st().cur == 2, st())
sh('w31ctl desktop 1; w31ctl win-at $(idt a) 100 100 500 300; w31ctl win-at $(idt c) 700 500 500 300'); key('meta_l'); time.sleep(.5); shot('ov-antes')
# grade de 3 desktops em 1600x1000: 2 colunas; acha as celulas pela mesma conta do WM
def cell(n, i, W=1600, H=1000, G=28, L=22):
    best = None
    for c in range(1, n + 1):
        r = -(-n // c); k = min((W - G * (c + 1)) / c / W, ((H - (G + L) * r - G) / r) / H)
        if not best or k > best[0]: best = (k, c, r)
    k, c, r = best; k = min(k, .6); cw, ch = int(W * k), int(H * k); gx, gy = cw + G, ch + G + L
    return (W - (c * gx - G)) // 2 + i % c * gx, (H - (r * gy - G)) // 2 + i // c * gy, k
x0, y0, k = cell(3, 0); x1, y1, _ = cell(3, 1)
drag(x0 + 300 * k, y0 + 250 * k, x1 + 500 * k, y1 + 500 * k, hold=True); shot('ov-arrastando'); qmp.btn(False); time.sleep(.4)
s = st(); check('overview: arrastar janela muda de desktop', s['a'].desk == 2, s); shot('ov-depois')
click(x1 + 1500 * k, y1 + 900 * k); s = st(); check('overview: clique vai para o desktop', s.cur == 2, s)
sh('w31ctl win-minimize $(idt b)'); a = st()
sh('pkill -9 -x w31-wm; sleep 1'); b = wait(lambda s: len(s.wins) == 3)
check('WM morto com -9: tudo volta igual', repr(a) == repr(b), (a, b)); shot('reinicio')
key('meta_l-shift-r'); time.sleep(1); check('Super+Shift+R recarrega', repr(st()) == repr(b), st())
click(1500, 700, 'right'); time.sleep(.5); shot('menu-fundo'); key('esc')
key('meta_l-shift-q'); time.sleep(.2); shot('sair'); key('esc'); check('confirmacao de saida cancela', len(st().wins) == 3, st())
key('meta_l-d'); check('Super+D minimiza tudo', all('m' in w.fl for w in st().wins if w.desk == st().cur), st())
finish()
