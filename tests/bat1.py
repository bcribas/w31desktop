# Bateria na barra, com uma de mentira em ~/bateria: aparece, muda de cor, avisa uma vez por nivel, menu, some
from lib import *
G, Y, R_ = (0, 0xC0, 0), (255, 255, 0), (255, 0, 0); TEAL = (0, 128, 128)
def bat(pct, st='Discharging', ac=0, extra=''): sh(f'mkdir -p ~/bateria/BAT0 ~/bateria/AC; cd ~/bateria; echo Battery > BAT0/type; echo Mains > AC/type; echo {ac} > AC/online; echo {pct} > BAT0/capacity; echo {st} > BAT0/status; echo {pct * 500000} > BAT0/energy_now; echo 50000000 > BAT0/energy_full; echo 62500000 > BAT0/energy_full_design; echo 10000000 > BAT0/power_now; {extra}'); time.sleep(1.1)
backup(); sh('rm -rf ~/bateria/*; rm -f ~/.config/w31/bar.ini ~/.config/w31/bar.pos ~/.config/w31/icons.ini; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); pkill -x w31-bar; sleep 2.5'); move(500, 800)
b0 = bar(); check('sem bateria: nada na barra', b0 and b0[2] < 420, b0)
bat(55); b = bar(); im = grab(); box = lambda b: (b[0], b[1], b[0] + b[2], b[1] + b[3]); shot('bateria')
check('com bateria, a barra cresce', b[2] - b0[2] in range(40, 70), (b0, b)); check('verde', count(im, G, box(b)) > 30, count(im, G, box(b))); note = lambda: grab().getpixel((1500, 60)) != TEAL; check('sem aviso', not note())
# onde ela esta: pelos pontos verdes
xs = [x for x in range(b[0], b[0] + b[2]) if im.getpixel((x, b[1] + 8)) == G]; bx = (xs[0] + 3) if xs else b[0] + b[2] - 100; by = b[1] + 10
h = heard("echo 19 > ~/bateria/BAT0/capacity", 2); shot('bateria-20'); check('20%: avisa', until(note, 2)); check('com som', h == ['warning.wav'], h); im = grab(); check('e fica amarela', count(im, Y, box(bar())) > 8, count(im, Y, box(bar())))
check('o aviso some sozinho', until(lambda: not note(), 8)); bat(17); time.sleep(.8); check('nao repete no mesmo nivel', not note())
bat(9); check('10%: avisa de novo', until(note, 2)); im = grab(); check('e fica vermelha', count(im, R_, box(bar())) > 3, count(im, R_, box(bar())))
bat(4); time.sleep(6.5); shot('bateria-5'); check('5%: o aviso fica na tela', note()); bat(5, 'Charging', 1); check('ligar o carregador tira o aviso', until(lambda: not note(), 3)); shot('bateria-carga'); check('raio de carregando', count(grab(), Y, box(bar())) > 8)
bat(15); check('nova descarga: avisa outra vez', until(note, 2)); bat(80, 'Charging', 1); until(lambda: not note(), 3)
# menu
w1 = bar()[2]; click(bx, by); time.sleep(.4); shot('bateria-menu'); key('s'); time.sleep(.5); check('menu tira a porcentagem', 'battery-percent = 0' in cfg('bar.ini') and bar()[2] < w1 - 15, (cfg('bar.ini'), w1, bar()))
click(bx + 20, by); time.sleep(.4); key('s'); time.sleep(.5); check('e devolve', 'battery-percent = 1' in cfg('bar.ini') and bar()[2] == w1, (w1, bar()))
click(bx, by, 'right'); s = wait(lambda s: s['w31-control'], 5); check('botao direito abre a Energia', s['w31-control'], s); time.sleep(.6); shot('bateria-energia'); sh('killapps')
w1 = bar()[2]; sh('rm -rf ~/bateria/*'); check('tirou a bateria: some da barra', until(lambda: w1 - bar()[2] == b[2] - b0[2], 4), (b0, b, w1, bar())) # (o envelope pode ter ganho um numero)
restore(); sh('pkill -x w31-bar'); time.sleep(1.5); finish()
