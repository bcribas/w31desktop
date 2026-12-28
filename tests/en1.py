# Todos os assuntos do Painel e os menus em ingles: so abrir ja confere se os textos cabem e se ha letra repetida (ver pt1.py)
from lib import *
backup(); sh('rm -f ~/textos.log; w31ctl desktop 1; killapps')
ids = re.findall(r'^\t\{ "([a-z]+)", "', open(ROOT + '/src/control/main.c').read(), re.M); check('achou os assuntos', len(ids) >= 20, ids)
bad = [a for a in ids + ['pointer', ''] if not ctl(a)]; check('todos abrem', not bad, bad); sh('systemctl --user stop app-ctl; w31ctl win-restore $(idof w31-progman); w31ctl win-focus $(idof w31-progman)'); time.sleep(.5)
def menus(first, n):
    key(first); time.sleep(.3)
    for _ in range(n - 1): key('right'); time.sleep(.2)
    key('esc', 'esc'); time.sleep(.2)
menus('alt-f', 4); sh('app fm w31-fileman ~'); check('Gerenciador de Arquivos', wait(lambda s: s['w31-fileman'], 5)['w31-fileman']); time.sleep(1); menus('alt-f', 8)
sh('app m w31-mines'); check('Campo Minado', wait(lambda s: s['w31-mines'], 5)['w31-mines']); time.sleep(.5); menus('alt-g', 2); sh('killapps'); restore(); finish()
