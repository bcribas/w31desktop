# Atalhos da barra: o clique abre o programa ou vai ate a janela dele; num terminal, abre sempre mais uma. Ctrl e o botao do meio abrem mais uma de qualquer um
from lib import *
def bar(): l = [x for x in sh('w31ctl list').splitlines() if x.startswith('bar ')]; return tuple(map(int, l[0].split()[1:])) if l else None
n = lambda a, s=None: [w for w in (s or st()).wins if a in w.app.lower()]
def clica(i, a, quantas, botao='left', prazo=8): click(X + 22 * i, Y, botao); s = wait(lambda s: len(n(a, s)) >= quantas, prazo); time.sleep(.5); return len(n(a))
backup()
try:
    sh("""killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); printf '[shortcuts]\\nitem = foot\\nitem = org.gnome.Ptyxis\\nitem = w31-mines\\n' > ~/.config/w31/bar.ini; pkill -x w31-bar; sleep 2"""); until(lambda: bar() and bar()[2] > 100, 5); time.sleep(1); b = bar(); X, Y = b[0] + 22, b[1] + b[3] // 2; shot('bar3')
    v = [clica(0, 'foot', i) for i in (1, 2, 3)]; check('foot: cada clique abre mais uma janela', v == [1, 2, 3], v)
    sh('w31ctl desktop next; sleep .4'); v = clica(0, 'foot', 4); s = st(); check('aberto noutro desktop: abre aqui, sem sair do lugar', v == 4 and s.cur == 2 and sum(w.desk == 2 for w in n('foot', s)) == 1, s)
    sh('killapps; w31ctl desktop 1; sleep .4'); v = [clica(1, 'ptyxis', i) for i in (1, 2, 3)]; check('Ptyxis tambem', v == [1, 2, 3], v)
    sh('killapps; sleep .5'); v = [clica(2, 'mines', 1), clica(2, 'mines', 2, prazo=2)]; check('os outros: o segundo clique vai ate a que ja existe', v == [1, 1], v)
    sh('w31ctl desktop next; sleep .3'); clica(2, 'mines', 2, prazo=1); s = st(); check('mesmo noutro desktop', s.cur == 1 and s.focus and 'mines' in s.focus.app, s)
    v = clica(2, 'mines', 2, 'middle'); check('o botao do meio abre outra', v == 2, v); qmp.key('ctrl', True); v = clica(2, 'mines', 3); qmp.key('ctrl', False); check('e Ctrl+clique', v == 3, v)
finally: qmp.key('ctrl', False); sh('killapps; w31ctl desktop 1'); restore(); sh('pkill -x w31-bar; sleep 1.5')
finish()
