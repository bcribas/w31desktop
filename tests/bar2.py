# Tamanho da barra: atalhos, bandeja, bateria, volume e relogio mudam juntos (pelo menu, e com a interface ampliada).
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
G = (0, 0xC0, 0)
backup(); sh('''killapps; rm -f ~/.config/w31/bar.ini ~/.config/w31/bar.pos ~/.config/w31/wm.ini; w31ctl reload; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman)
mkdir -p ~/bateria/BAT0 ~/bateria/AC; cd ~/bateria; echo Battery > BAT0/type; echo Mains > AC/type; echo 0 > AC/online; echo 55 > BAT0/capacity; echo Discharging > BAT0/status; echo 27500000 > BAT0/energy_now; echo 50000000 > BAT0/energy_full; echo 62500000 > BAT0/energy_full_design; echo 10000000 > BAT0/power_now; pkill -x w31-bar; sleep 2.5'''); move(500, 800)
def steady():
    b = bar()
    for _ in range(20):
        time.sleep(.3); n = bar()
        if n == b: break
        b = n
    time.sleep(.3); return b
def ink(im, b, k): # altura das letras do relogio: linhas com preto nos ultimos 40*k pontos
    x0, y0, w, h = b; q = [y for y in range(y0 + int(4 * k), y0 + h - int(3 * k)) if any(sum(im.getpixel((x, y))) < 150 for x in range(x0 + w - int(40 * k), x0 + w - int(9 * k)))]
    return q[-1] - q[0] + 1 if q else 0
b0 = steady(); im = grab(); i0 = ink(im, b0, 1); g0 = count(im, G, (b0[0], b0[1], b0[0] + b0[2], b0[1] + b0[3])); move(500, 800)
check('tamanho pequeno: barra de 20', b0[3] == 20 and i0 >= 7 and g0 > 30, (b0, i0, g0)); shot('barra-16')
def size_menu(): b = bar(); click(b[0] + 5, b[1] + b[3] // 2, 'right'); time.sleep(.3); key(MENU); time.sleep(.5); move(500, 800); return steady()
MENU = 's'
for px, hh in ((24, 30), (32, 38)):
    b = size_menu(); im = grab(); q = b[3] / b0[3]; i = ink(im, b, q); g = count(im, G, (b[0], b[1], b[0] + b[2], b[1] + b[3])); shot(f'barra-{px}')
    check(f'{px}: a barra tem {hh} de altura', b[3] == hh, b); check(f'{px}: relogio cresceu junto', abs(i - i0 * q) <= 1.6, (i0, i, q)); check(f'{px}: bateria tambem', g0 * q * q * .75 < g < g0 * q * q * 1.3, (g0, g, q))
    five = 5 * (px + 6) + 10; check(f'{px}: tudo na mesma proporcao', abs((b[2] - five) - (b0[2] - 120) * q) < 10, (b0, b)); check(f'{px}: inteira na tela', b[0] >= 0 and b[0] + b[2] <= W, b)
    click(b[0] + b[2] - int(15 * q), b[1] + b[3] // 2); time.sleep(.5); check(f'{px}: clicar no relogio abre o calendario', count(grab(), (0, 0, 128), (W - 500, b[3], W, 400)) > 200); key('esc'); time.sleep(.3)
check('fica gravado', 'icon-size = 32' in cfg('bar.ini') or 'icon-size=32' in cfg('bar.ini'), cfg('bar.ini'))
ini('zoom', 1.5); b = steady(); check('com a interface em 150% tudo cresce mais', abs(b[3] - 57) <= 1, b); shot('barra-32-150'); ini('zoom', 1); steady()
b = size_menu(); check('mais uma vez: volta ao pequeno, igual ao comeco', b[2:] == b0[2:], (b0, b))
sh('rm -rf ~/bateria/*'); restore(); sh('pkill -x w31-bar'); finish()
