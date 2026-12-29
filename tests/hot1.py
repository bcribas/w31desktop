# O monitor cai e volta (muitos fazem isso ao dormir): a resolucao e a frequencia guardadas voltam sozinhas, com a tela a vista, trancada ou apagada
# O papel de parede grande e' de proposito: enquanto o window manager o desenha, o monitor novo ainda nao existe para o wlr-randr
from lib import *
PW = 'teste31'; REGRA = '/etc/udev/rules.d/99-w31-teste.rules'
modo = lambda: (re.search(r'(\d+x\d+) px, (\d+)\.\d+ Hz \(.*current', sh('wlr-randr')) or [''])[0].split(' (')[0]; bom = lambda: modo() == '1920x1080 px, 60.000000 Hz'
def cai(): # o kernel dá o conector por vazio, e depois procura de novo
    n = sh('grep -ac "Virtual-1. disconnected" ~/w31.log').strip()
    sh('''S=$(ls -d /sys/class/drm/card*-Virtual-1); C=$(dirname $(readlink -f $S)); ev() { echo "change $(cat /proc/sys/kernel/random/uuid) HOTPLUG=1" | sudo tee $C/uevent; }
echo off | sudo tee $S/status; ev; sleep .6; echo detect | sudo tee $S/status; ev; sleep .5'''); return sh('grep -ac "Virtual-1. disconnected" ~/w31.log').strip() != n
backup()
try:
    sh(f'''echo dev:{PW} | sudo chpasswd; pkill -x swayidle; echo 'SUBSYSTEM=="drm", ENV{{SYNTH_ARG_HOTPLUG}}=="1", ENV{{HOTPLUG}}="1"' | sudo tee {REGRA}; sudo udevadm control --reload
mkdir -p ~/lab; convert -size 3440x1440 plasma:fractal -depth 8 ~/lab/grande.png; printf 'zoom = 1\nwallpaper = /home/dev/lab/grande.png\nwallpaper-mode = fill\n' > ~/.config/w31/wm.ini; w31ctl reload
for k in "$(wlr-randr --json | python3 -c 'import json,sys; o=json.load(sys.stdin)[0]; print(*[o[k] or "" for k in ("make","model","serial")])' | sed 's/ *$//')" Virtual-1; do [ -n "$k" ] && printf "[$k]\\non = 1\\nmode = 1920x1080@60.000\\npos = 0,0\\nscale = 1\\ntransform = normal\\n"; done > ~/.config/w31/displays.ini
killapps; w31ctl desktop 1; app t1 foot; waitwin 1; w31ctl maximize; w31-control --displays; sleep 1''') # na volta a VM perde a marca do monitor, e a chave passa a ser o nome dele
    check('o modo guardado vale', bom(), modo())
    for i in (1, 2): check(f'caiu e voltou ({i})', cai()); check(f'e o modo guardado tambem ({i})', until(bom, 8), modo())
    sh('app sv w31-saver --test saver.name=lines; sleep .8'); cai(); check('com o protetor na tela', until(bom, 8), modo()); sh('w31-saver --stop')
    sh('(setsid w31-lock >/dev/null 2>&1 &); sleep 1.2'); check('trancada', bool(sh('pgrep -x swaylock').strip())); cai(); check('com a tela trancada', until(bom, 8), modo())
    sh("wlopm --off '*'; sleep .6"); cai(); sh('w31-lock --wake; sleep .5'); check('trancada e apagada', until(bom, 8), modo())
    time.sleep(.5); key(*PW, 'ret'); check('a senha abre', until(lambda: not sh('pgrep -x swaylock').strip())); check('e desbloqueada continua nele', bom(), modo()); shot('hot1')
finally:
    sh(f"pkill -x swaylock; w31-saver --stop; sudo rm -f {REGRA}; sudo udevadm control --reload; killapps; rm -rf ~/lab ~/.config/w31/displays.ini; wlr-randr --output Virtual-1 --on --mode 1600x1000; sleep .8"); restore()
check('a tela dos testes voltou', modo().startswith('1600x1000'), modo())
finish()
