# Dois monitores, o segundo de mentira a direita: entre eles a janela passa sem grudar e sem moldura; na borda de fora do segundo, resiste e encaixa nele
from lib import *
import lib
AZ = (0, 0, 128)
backup()
try:
    sh("touch ~/w31-dois; printf 'zoom = 1\\nanimation = off\\n' > ~/.config/w31/wm.ini; bash ~/w31/tests/guest-session.sh >/dev/null 2>&1; rm ~/w31-dois; wlr-randr --output Virtual-1 --mode 1600x1000 --pos 0,0 --output HEADLESS-1 --custom-mode 1600x1000 --pos 1600,0; sleep 1")
    o = re.findall(r'^(\S+) .*?Position: (\d+),(\d+)', sh('wlr-randr'), re.M | re.S); check('os dois lado a lado', o == [('Virtual-1', '0', '0'), ('HEADLESS-1', '1600', '0')], sh('wlr-randr | grep -v " Hz"')); lib.W = 3200 # o tablet cobre os dois
    sh('killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); app t1 foot; waitwin 1; sleep .4')
    def leva(x0, y0, x1, y1, solta=True, passos=20):
        sh(f'w31ctl win-at $(idof foot) {x0} {y0} 600 400; sleep .4'); x, y = x0 + 300, y0 - 10; move(x, y); qmp.btn(True); time.sleep(.08)
        for i in range(1, passos + 1): qmp.move(x + (x1 - x) * i / passos, y + (y1 - y) * i / passos)
        time.sleep(.3); a = st()['foot']; im = grab()
        if solta: qmp.btn(False); time.sleep(.4)
        return a, im
    azul = lambda im, x: im.getpixel((x, 330)) == AZ and im.getpixel((x, 700)) == AZ # um lado em pe da moldura, na altura de baixo e de cima
    a, _ = leva(900, 300, 1200 + 14, 290); check('entre os monitores nao gruda', a.x == 914, a)
    for x in (1599, 1600): a, im = leva(900, 300, x, 500); s = st()['foot']; check(f'ponteiro em {x}, na divisa: nem moldura nem encaixe', not azul(im, 803) and not azul(im, 1603) and 't' not in s.fl and s.x == x - 300, (a, s))
    a, _ = leva(2300, 300, 2300 + 300 + 312, 290); check('na borda de fora do segundo, gruda', a.x == 3200 - 600 - 5, a)
    a, im = leva(2300, 300, 3199, 500); s = st()['foot']; check('e com o ponteiro nela a moldura aparece la', azul(im, 2403), a); check('onde encaixa', 't' in s.fl and abs(s.x - 2405) < 2 and s.x + s.w <= 3195, s)
    a, im = leva(900, 300, 3199, 980); s = st()['foot']; check('de um monitor ao canto do outro', 't' in s.fl and abs(s.x - 2405) < 2 and 500 < s.y < 540, s); sh('w31ctl restore; sleep .3'); s = st()['foot']; check('restaurar volta ao primeiro', (s.x, s.y, s.w, s.h) == (900, 300, 600, 400), s)
    # os dois apagados por inatividade, e so o primeiro se desconecta ao dormir: nenhum acende antes da hora, e os dois acendem juntos
    cabo(True); sh("pkill -x swayidle; w31-idle --off; sleep .5"); cai(); time.sleep(1); um = lambda: sh('cat /sys/class/drm/card*-Virtual-1/dpms').strip(); a = um(), sh('wlopm'); check('os dois continuam apagados', a[0] == 'Off' and a[1].split() == ['HEADLESS-1', 'off'], a)
    r = sh('pgrep -xo river'); cai(); cai(); v = [sh('notify-send "no escuro"; python3 ~/w31/tests/camada.py').strip() for _ in range(2)]; check('o primeiro cai mais duas vezes, e um aviso no escuro nao derruba a sessao', v == ['configure'] * 2 and sh('pgrep -xo river') == r and um() == 'Off', (v, r, um()))
    sh('w31-idle --on'); check('e acordam os dois', until(lambda: um() == 'On' and sorted(sh('wlopm').split()) == ['HEADLESS-1', 'Virtual-1', 'on', 'on'], 4), (um(), sh('wlopm')))
finally:
    cabo(False); lib.W = 1600; qmp.btn(False); sh('killapps; rm -f ~/w31-dois; bash ~/w31/tests/guest-session.sh >/dev/null 2>&1'); restore()
finish()
