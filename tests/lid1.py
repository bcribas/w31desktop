# Tampa do laptop: opcoes do Painel, monitor externo, tomada/bateria e suspensao de verdade (S3). So em VM: usa /dev/uinput e test_power
from lib import *
PW = 'teste31'
status = lambda: qmp.q('query-status')['status']
def lid(v): sh(f'echo {v} > /run/tampa'); time.sleep(.2)
locked = lambda: bool(sh('pgrep -x swaylock').strip())
ours = lambda: 'handle-lid-switch' in sh('systemd-inhibit --list --no-pager --no-legend')
screen = lambda: sh('wlopm').strip()
def until(f, t=6):
    e = time.time() + t
    while not f() and time.time() < e: time.sleep(.15)
    return f()
def unlock(): time.sleep(.5); key(*PW, 'ret'); return until(lambda: not locked())
# o virtio_gpu trava para sempre em virtio_gpu_cursor_plane_update depois de uma suspensao: aqui, cursor por software
sh('touch ~/w31-sem-cursor; bash ~/w31/tests/guest-session.sh >/dev/null 2>&1; rm ~/w31-sem-cursor')
sh(f'''echo dev:{PW} | sudo chpasswd 2>/dev/null; sudo modprobe test_power 2>/dev/null; systemctl is-active -q tampa || {{ sudo systemd-run -q --collect --unit=tampa python3 /home/dev/w31/tests/tampa.py; sleep 1; }}
echo 0 > /run/tampa; [ -f ~/power.bak ] || cp ~/.config/w31/power.ini ~/power.bak 2>/dev/null; rm -f ~/.config/w31/power.ini; w31ctl desktop 1; killapps; sleep .5''')
check('sem escolha, quem cuida e o sistema', not ours())
# escolher no Painel: bloquear na tomada, so apagar na bateria
sh('app ctl w31-control power'); wait(lambda s: s['w31-control'], 5); time.sleep(.8); shot('lid-painel')
key('alt-d', 'home', 'down', 'alt-g', 'end', 'ret'); time.sleep(1); c = sh('cat ~/.config/w31/power.ini'); check('gravado', 'lid-ac = lock' in c and 'lid-battery = off' in c, c)
check('a sessao assume a tampa', until(ours), sh('systemd-inhibit --list --no-pager'))
lid(1); check('na tomada: tranca', until(locked)); check('e apaga a tela', until(lambda: screen().endswith('off')), screen()); time.sleep(2); check('sem suspender', status() == 'running', status())
lid(0); check('abrir acende', until(lambda: screen().endswith('on')), screen()); check('e pede a senha', locked()); check('a senha abre', unlock())
bat = 'test_ac' in sh('ls /sys/class/power_supply')
if bat:
    sh('echo off | sudo tee /sys/module/test_power/parameters/ac_online; echo discharging | sudo tee /sys/module/test_power/parameters/battery_status'); time.sleep(2.5)
    lid(1); check('na bateria: so apaga', until(lambda: screen().endswith('off')) and not locked(), (screen(), locked())); lid(0); check('e acende', until(lambda: screen().endswith('on')), screen()); sh('echo on | sudo tee /sys/module/test_power/parameters/ac_online; echo charging | sudo tee /sys/module/test_power/parameters/battery_status')
else: print('(sem test_power: tomada/bateria nao testado)')
# a barra morre: a trava some com ela, e volta quando a barra volta
sh('pkill -KILL -x w31-bar'); check('sem a barra, volta a suspender', not until(ours, 0)); check('a barra volta e reassume', until(ours, 8))
# laptop com monitor externo: river aninhado com duas saidas, HEADLESS-1 no papel da tela embutida
E = 'export XDG_RUNTIME_DIR=~/rt2 WAYLAND_DISPLAY=wayland-1 XDG_CONFIG_HOME=~/rt2/cfg W31_PANEL=HEADLESS-1; '
n = lambda c: sh(E + c)
sh('''systemctl --user stop app-dois 2>/dev/null; rm -rf ~/rt2; mkdir -pm700 ~/rt2/cfg/w31
app dois env XDG_RUNTIME_DIR=$HOME/rt2 XDG_CONFIG_HOME=$HOME/rt2/cfg W31_PANEL=HEADLESS-1 WAYLAND_DISPLAY= DISPLAY= WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=2 WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman river -c w31-wm; sleep 2''')
outs = lambda: re.sub(r'\s+', ' ', n("wlr-randr | grep -E '^[A-Z]|Enabled|Position'")); a = outs(); n('(foot > /dev/null 2>&1 &); sleep 1.5; w31ctl monitor right; w31ctl monitor right; sleep .5')
W = lambda: int((re.search(r'^win \S+ \d+ \S* (-?\d+)', n('w31ctl list'), re.M) or [0, -1])[1])
pos = lambda: (re.search(r'HEADLESS-2.*?Position: (\d+)', outs()) or [0, '-1'])[1]
lid(1); until(locked); n('w31-control --lid lock; sleep 1.2'); b = outs(); check('com outro monitor: so a tela embutida apaga', re.search(r'HEADLESS-1.*?Enabled: no', b) and re.search(r'HEADLESS-2.*?Enabled: yes', b), b); x = W(); check('a janela vai para o externo', x >= int(pos()), (x, pos()))
n('w31-control --displays; sleep .8'); check('reaplicar os monitores nao a acende', outs() == b, outs())
lid(0); n('w31-control --lid open; sleep 1'); c = outs(); check('abrir devolve o arranjo', sorted(re.findall(r'(HEADLESS-\d).*?Enabled: (\w+) Position: (\S+)', c)) == sorted(re.findall(r'(HEADLESS-\d).*?Enabled: (\w+) Position: (\S+)', a)), (a, c)); sh('systemctl --user stop app-dois; rm -rf ~/rt2')
if locked(): unlock()
# padrao: suspender de verdade, voltar trancado
sh('rm -f ~/.config/w31/power.ini'); check('de volta ao padrao, solta a tampa', until(lambda: not ours())); lid(1); check('fechar suspende', until(lambda: status() == 'suspended', 40), status())
time.sleep(1); lid0 = time.time(); qmp.q('system_wakeup'); time.sleep(3); lid(0); check('volta trancado', until(locked), sh('sudo journalctl -b -u systemd-logind -n 6 -o cat')); time.sleep(1); shot('lid-volta'); check('tela acesa', until(lambda: screen().endswith('on'), 8), screen()); check('a senha abre depois de suspender', unlock()); time.sleep(.5); shot('lid-fim')
sh('sudo systemctl stop tampa; [ -f ~/power.bak ] && mv ~/power.bak ~/.config/w31/power.ini; sudo modprobe -r test_power 2>/dev/null'); renew(); finish()
