# Troca de resolucao e monitor que some e volta: nada pode ficar fora do alcance.
from lib import *
def bar(): return next((tuple(map(int, l.split()[1:])) for l in sh('w31ctl list').splitlines() if l.startswith('bar ')), None)
def ligado(): return 'current' in sh('wlr-randr 2>&1')
def religa(): # o wlroots costuma recusar a primeira tentativa (igual ao w31-lock --wake)
    for i in range(1, 11):
        sh('wlr-randr --output Virtual-1 --on --mode 1600x1000 2>&1; sleep .7')
        if ligado(): return i
    return 0
def mode(m): sh(f'wlr-randr --output Virtual-1 {m}; sleep 1.2')
sh('killapps; w31ctl desktop 1; rm -f ~/.config/w31/bar.pos; w31ctl win-minimize $(idof w31-progman); app a foot -T Um; waitwin 1; app b foot -T Dois; waitwin 2; w31ctl win-maximize $(idof Dois); sleep 1.2')
mode('--custom-mode 3440x1440@60'); b = bar(); s = st(); check('barra vai para o canto da tela maior', b[0] + b[2] == 3440 - 38, b); d = next(w for w in s.wins if w.title == 'Dois'); check('maximizada acompanha', d.w == 3440, d)
sh('w31ctl win-at $(idof Um) 2900 1200 500 300'); mode('--mode 1600x1000'); b = bar(); u = next(w for w in st().wins if w.title == 'Um')
check('barra volta', b[0] + b[2] == 1600 - 38, b); check('janela continua alcancavel', u.x <= 1546 and u.y <= 1000, u)
sh('w31ctl win-at $(idof Um) 300 300 500 300'); mode('--off'); check('monitor desligou mesmo', not ligado()); n = religa()
check('monitor religou mesmo', ligado(), n); print('tentativas para religar:', n); sh('sleep .8'); s = st(); u = next((w for w in s.wins if w.title == 'Um'), None); b = bar()
check('monitor sumiu e voltou: janelas no lugar', u and (u.x, u.y) == (300, 300) and len(s.wins) == 2, s); check('barra no lugar', b and b[0] + b[2] == 1600 - 38, b)
sh('app c foot -T Tres; waitwin 3; sleep .4'); s = st(); c = next((w for w in s.wins if w.title == 'Tres'), None); check('janela nova abre com foco', c and s.focus is c, s)
key('alt-tab'); time.sleep(.3); check('teclado vivo', st().focus is not None); shot('monitor-voltou'); finish()
