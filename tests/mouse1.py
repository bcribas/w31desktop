# O unico mouse dorme e volta (Bluetooth, ou um hub que desliga): a barra de titulo, os icones, os menus, a barra e o protetor continuam respondendo a ele
from lib import *
def tira(): sh('''cd /sys/bus/serio/drivers/psmouse; for d in serio[0-9]*; do [ -e $d ] && echo $d | sudo tee unbind; done > ~/ps2
for d in /sys/bus/usb/drivers/usbhid/*:*; do ls $d/*/input/input*/ 2>/dev/null | grep -q ^mouse && basename $d; done > ~/usb; sudo tee /sys/bus/usb/drivers/usbhid/unbind < ~/usb''')
def poe(mexe=True):
    sh('for d in $(cat ~/ps2); do echo $d | sudo tee /sys/bus/serio/drivers/psmouse/bind; done; sleep .5; for d in $(cat ~/usb); do echo $d | sudo tee /sys/bus/usb/drivers/usbhid/bind; done; rm -f ~/ps2 ~/usb; sleep 1.2')
    if mexe: qmp.move(W - 9, H - 9); qmp.move(W - 5, H - 5)
ratos = lambda: int(sh('grep -c "^H.*mouse" /proc/bus/input/devices').strip() or 0)
def arrasta(quando):
    a = st()['foot']; drag(a.x + 150, a.y - 10, a.x + 250, a.y + 60); b = st()['foot']; check(quando + ': a barra de titulo arrasta', (b.x - a.x, b.y - a.y) == (100, 70), (a, b))
backup(); sh("killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); app t1 foot; waitwin 1; sleep .4")
try:
    n = ratos(); arrasta('antes'); tira(); check('sem mouse nenhum', n > 0 and ratos() == 0, (n, ratos())); time.sleep(.5); poe(); check('o mouse voltou', ratos() == n, (n, ratos())); arrasta('depois')
    f = st()['foot']; click(f.x + f.w - 30, f.y - 10); w = wait(lambda s: 'm' in s['foot'].fl)['foot']; check('o botao de minimizar responde', 'm' in w.fl, w)
    dbl(w.x + 38, w.y + 20); check('o icone volta com dois cliques', 'm' not in wait(lambda s: 'm' not in s['foot'].fl)['foot'].fl)
    click(1200, 700, 'right'); time.sleep(.4); im = grab(); check('o menu da mesa abre', count(im, (0, 128, 128), (1201, 701, 1300, 760)) < 3000, count(im, (0, 128, 128), (1201, 701, 1300, 760))); key('esc')
    # os programas do proprio w31 usam o mesmo caminho: a barra, o Painel
    c = ctl('mouse'); tira(); time.sleep(.4); poe(); click(c.x + c.w - 60, c.y + 60); check('o Cancelar do Painel responde', not wait(lambda s: not s['w31-control'], 3)['w31-control'], c)
    b = bar(); TEAL = (0, 128, 128); caixa = (b[0], b[1] + b[3] + 4, 1600, 200); antes = count(grab(), TEAL, caixa); click(b[0] + b[2] - 20, b[1] + 10); check('o relogio da barra abre o calendario', until(lambda: count(grab(), TEAL, caixa) < antes - 5000, 3), (antes, count(grab(), TEAL, caixa))); key('esc'); click(700, 900)
    # sai no meio de um arrasto: ninguem vai soltar o botao, e o proximo arrasto tem de comecar do zero
    sh('w31ctl win-focus $(idof foot)'); f = st()['foot']; drag(f.x + 150, f.y - 10, f.x + 200, f.y + 20, hold=True); tira(); time.sleep(.5); check('sem o mouse, o arrasto termina', 'op ' not in sh('w31ctl list')); qmp.btn(False); poe(); click(1300, 600) # o river ainda acha o botao apertado, e engole o primeiro clique
    arrasta('depois de sumir no meio de um arrasto')
    # o protetor: o mouse dormiu com ele na tela
    sh('pkill -x swayidle; app sv w31-saver --test saver.name=blank; sleep 1'); on = lambda: bool(sh('pgrep -x w31-saver').strip()); tira(); time.sleep(.3); poe(False); check('o protetor continua', on()); move(400, 400); move(460, 460); check('e sai quando o mouse que voltou se mexe', until(lambda: not on(), 3))
finally:
    if not ratos(): poe()
    sh('w31-saver --stop; killapps'); restore()
finish()
