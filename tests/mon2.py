# Dois monitores: um river aninhado (sem tela) com duas saidas, so para o Painel de Controle e as acoes de monitor
from lib import *
E = 'export XDG_RUNTIME_DIR=~/rt2 WAYLAND_DISPLAY=wayland-1 XDG_CONFIG_HOME=~/rt2/cfg; '
n = lambda c: sh(E + c)
sh('''systemctl --user stop app-dois 2>/dev/null; rm -rf ~/rt2; mkdir -pm700 ~/rt2/cfg/w31
app dois env XDG_RUNTIME_DIR=$HOME/rt2 XDG_CONFIG_HOME=$HOME/rt2/cfg WAYLAND_DISPLAY= DISPLAY= WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=2 WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman river -c w31-wm; sleep 2''')
outs = lambda: re.findall(r'^(\S+) .*?Position: (\d+),(\d+)', n('wlr-randr'), re.M | re.S)
o = outs(); check('duas saidas', len(o) == 2, n('wlr-randr') + sh('journalctl --user -u app-dois -n 8 -o cat --no-pager'))
n('(w31-control display > ~/rt2/ctl.log 2>&1 &); sleep 2')
def win(): m = re.search(r'^win (\S+) \d+ \S* (-?\d+) (-?\d+) (\d+) (\d+) w31-control', n('w31ctl list'), re.M); return m and (m[1], *map(int, m.groups()[1:]))
def snap(f): open(f'{ROOT}/tests/out/{f}.png', 'wb').write(subprocess.run(SSH + [E + 'grim -'], capture_output=True).stdout)
a = win(); check('dialogo aberto', bool(a), n('w31ctl list; cat ~/rt2/ctl.log')); snap('mon2')
if a:
    n('w31ctl win-focus ' + a[0] + '; w31ctl monitor right; sleep .5'); b = win(); n('w31ctl monitor left; sleep .5'); c = win(); check('monitor right/left leva a janela', b[1] != a[1] and c[1] != b[1], (a, b, c)); snap('mon2b')
# trocar de desktop com animacao: cada monitor desliza dentro de si, sem invadir o vizinho
from PIL import Image
n("printf 'animation = 5000\\nzoom = 1\\n' > ~/rt2/cfg/w31/wm.ini; w31ctl reload; sleep .6; w31ctl win-at " + win()[0] + " 1330 200 440 316; sleep 6"); q = win(); snap('mon2-anim0')
n('w31ctl desktop next; sleep .7'); snap('mon2-anim'); n('sleep 5'); g = Image.open(ROOT + '/tests/out/mon2-anim.png').convert('RGB'); y = q[2] + 100; line = [g.getpixel((x, y)) for x in range(g.size[0])]
z = [x for x, c in enumerate(line) if c != (0, 128, 128)]; check('desliza sem passar para o outro monitor', z and min(z) == 1280 and max(z) < q[1] + q[3], (q, z[:1], z[-1:]))
n('w31ctl desktop 1; sleep 6; printf "animation = off\n" > ~/rt2/cfg/w31/wm.ini; w31ctl reload; sleep .4'); check('e volta', win()[1:3] == q[1:3], (q, win()))
if len(o) == 2:
    (n0, *_), (n1, *_) = o
    open(ROOT + '/tests/out/displays.txt', 'w').write(sh('grep -n "displays.ini" ~/w31/src/control/display.c'))
    n(f'wlr-randr --output {n0} --pos 1920,0 --output {n1} --pos 0,0; sleep 1'); p = dict((x[0], x[1]) for x in outs()); check('inverter a ordem', p[n0] == '1920' and p[n1] == '0', p); n('sleep .5'); check('a janela continua a vista', bool(win()), n('w31ctl list')); snap('mon2c')
    n(f'wlr-randr --output {n1} --off; sleep 1.5'); w = win(); check('desligar um monitor traz as janelas', w and 1920 <= w[1] < 3840 or w and w[1] < 1920, w); snap('mon2d'); n(f'wlr-randr --output {n1} --on; sleep 1'); check('religar', len(outs()) == 2)
n('w31ctl win-close ' + (win() or ['x'])[0]); sh('systemctl --user stop app-dois; rm -rf ~/rt2'); finish()
