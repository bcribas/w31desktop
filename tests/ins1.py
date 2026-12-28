# Abrir um desktop entre dois que ja existem: pelo teclado, pelo menu da janela, pela barra e arrastando na tela de desktops
# limite: 240 segundos
from lib import *
def where(): return {w.title: w.desk for w in st().wins}
def up(*nomes): # um terminal em cada desktop, a partir do 1
    sh('killapps; w31ctl desktop 1'); wait(lambda s: s.n == 1 and not s.wins)
    for i, n in enumerate(nomes): sh(f'w31ctl desktop {i + 1}; app {n} foot -T {n}; waitwin {i + 1}')
    sh('w31ctl desktop 1'); time.sleep(.5)
def wid(t): return next(w.id for w in st().wins if w.title == t)
def cells(im): # onde estao os desktops na tela que mostra todos: pelas areas verde-azuladas
    T = (0, 128, 128); cols = [x for x in range(W) if sum(im.getpixel((x, y)) == T for y in range(0, H, 7)) > 4]; r = []
    for x in cols:
        if r and x - r[-1][1] <= 3: r[-1][1] = x
        else: r.append([x, x])
    return [q for q in r if q[1] - q[0] > 40]
backup(); sh('rm -f ~/.config/w31/{wm,bar}.ini; w31ctl reload; w31ctl win-minimize $(idof w31-progman)'); move(800, 900); until(bar, 10)
try:
    # o caso pedido: seis desktops, e uma janela que deve ficar sozinha no 2
    up('a', 'b', 'c', 'd', 'e', 'f'); check('seis desktops ocupados e um vazio no fim', st().n == 7, st())
    sh('w31ctl desktop 1; app novo foot -T novo; waitwin 7; sleep .3; w31ctl win-focus $(w31ctl list | grep -P "\\tnovo" | cut -d" " -f2)'); time.sleep(.3); key('meta_l-shift-n'); s = wait(lambda s: s.cur == 2); check('Super+Shift+N: a janela fica sozinha no 2, as outras so andam uma casa', where() == dict(a=1, novo=2, b=3, c=4, d=5, e=6, f=7) and s.cur == 2 and s.n == 8 and s.focus.title == 'novo', s)
    key('meta_l-shift-n'); time.sleep(.5); s = st(); check('sozinha no seu desktop: outra vez nao muda nada', where()['novo'] == 2 and s.n == 8 and s.cur == 2, s)
    sh('w31ctl desktop 1'); time.sleep(.4); key('meta_l-grave_accent'); check('Super+` ainda sabe qual era o ultimo', wait(lambda s: s.cur == 2).cur == 2)
    sh('w31ctl win-close ' + wid('novo')); wait(lambda s: len(s.wins) == 6); sh('w31ctl desktop 1'); s = wait(lambda s: s.n == 7); check('esvaziou e a pessoa saiu: os outros voltam para o lugar', where() == dict(a=1, b=2, c=3, d=4, e=5, f=6), s)
    # abrir primeiro o lugar, depois a janela
    key('meta_l-n'); s = wait(lambda s: s.cur == 2); check('Super+N: um desktop vazio logo depois do 1', s.cur == 2 and where()['b'] == 3 and not [w for w in s.wins if w.desk == 2], s)
    key('meta_l-n'); time.sleep(.5); s = st(); check('num desktop vazio, nao abre outro', s.cur == 2 and where()['b'] == 3, s)
    sh('app g foot -T g; waitwin 7'); time.sleep(.3); check('a janela aberta ali fica ali', where()['g'] == 2 and where()['b'] == 3, where()); sh('w31ctl desktop 5'); time.sleep(.3); check('e nada muda depois', where() == dict(a=1, g=2, b=3, c=4, d=5, e=6, f=7), where())
    sh('w31ctl desktop insert 2'); s = wait(lambda s: s.cur == 2); check('pela linha de comando, no lugar pedido', s.cur == 2 and where()['g'] == 3 and where()['a'] == 1, s); sh('w31ctl desktop 1'); time.sleep(.4); check('vazio some ao sair', where()['g'] == 2, where())
    sh('w31ctl desktop 7; w31ctl desktop insert'); time.sleep(.4); s = st(); check('depois do ultimo: e o vazio de sempre', s.cur == 8 and s.n == 8, s); sh('w31ctl desktop 1')
    # o menu da janela
    up('a', 'b', 'c'); sh('w31ctl desktop 1; app m foot -T m; waitwin 4'); time.sleep(.4); key('alt-spc'); time.sleep(.4); shot('ins-menu'); key('d'); time.sleep(.5); shot('ins-menu2'); key('n'); s = wait(lambda s: s.cur == 2 or any(w.title == 'm' and w.desk == 2 for w in s.wins)); check('menu da janela, Mandar para o Desktop, Novo', where() == dict(a=1, m=2, b=3, c=4), s)
    # arrastando para o vao entre dois, na tela de desktops
    up('a', 'b', 'c'); sh('w31ctl desktop 1; app m foot -T m; waitwin 4; w31ctl win-at $(w31ctl list | grep -P "\\tm" | cut -d" " -f2) 100 500 700 400; w31ctl win-at $(w31ctl list | grep -P "\\ta" | cut -d" " -f2) 800 60 600 300'); time.sleep(.5)
    key('meta_l'); time.sleep(1.2); im = grab(); shot('ins-tela'); c = cells(im); check('a tela mostra os quatro desktops', len(c) >= 2, c)
    x0, x1 = c[0]; k = (x1 - x0 + 1) / W; ys = [y for y in range(H) if im.getpixel((x0 + 3, y)) == (0, 128, 128)]; y0 = ys[0]; px, py = x0 + 450 * k, y0 + 700 * k; gx = (c[0][1] + c[1][0]) // 2
    drag(px, py, gx, py, hold=True); time.sleep(.4); shot('ins-marca'); n = count(grab(), (255, 255, 0)); check('a marca amarela mostra onde vai entrar', n > 200, n)
    qmp.btn(False); time.sleep(.8); shot('ins-solta'); check('soltar no vao abre um desktop so para ela', where() == dict(a=1, m=2, b=3, c=4), where()); check('e a marca some', count(grab(), (255, 255, 0)) == 0); key('esc'); time.sleep(.6)
    key('meta_l'); time.sleep(1.2); c = cells(grab()); x0, x1 = c[1]; drag(x0 + 450 * k, py, (c[1][1] + c[2][0]) // 2, py); time.sleep(.6); check('a janela ja sozinha, solta ao lado do proprio desktop, fica onde esta', where() == dict(a=1, m=2, b=3, c=4), where()); key('esc'); time.sleep(.6)
    key('meta_l'); time.sleep(1.2); c = cells(grab()); x0, x1 = c[1]; drag(x0 + 450 * k, py, (c[2][0] + c[2][1]) // 2, py); time.sleep(.6); check('soltar no meio de um desktop continua mandando para ele', where() == dict(a=1, m=2, b=2, c=3), where()); key('esc'); time.sleep(.6)
    # a barra: botao direito no monitorzinho
    up('a', 'b'); b = bar(); click(b[0] + 141, b[1] + 10, 'right'); time.sleep(.5); shot('ins-barra'); key('i'); s = wait(lambda s: s.cur == 2); check('menu do numero do desktop, na barra', s.cur == 2 and where()['b'] == 3, s); sh('w31ctl desktop 1')
    # limite e o desktop com um so programa e o dialogo dele
    up('a', 'b'); sh('for i in $(seq 40); do w31ctl desktop insert 2; app l$i foot -T l$i; sleep .12; done'); time.sleep(2); s = st(); check('muitos: para no limite, sem perder nenhuma janela', 3 <= s.n <= 32 and len(s.wins) >= 38 and all(1 <= w.desk <= 32 for w in s.wins), (s.n, len(s.wins)))
finally: sh('killapps; killapps; w31ctl desktop 1'); restore()
finish()
