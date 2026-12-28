# Protetores de tela: aparecem, somem com o mouse ou o teclado, senha, Painel, tempo ocioso (minutos de 2 s), dois monitores
from lib import *
PW = 'teste31'; TEAL = (0, 128, 128)
locked = lambda: bool(sh('pgrep -x swaylock').strip()); on = lambda: bool(sh('pgrep -x w31-saver').strip())
covered = lambda: count(grab(), TEAL) == 0
def ini(t): sh("cat > ~/.config/w31/saver.ini <<'E'\n" + t + '\nE')
backup(); sh(f"echo dev:{PW} | sudo chpasswd 2>/dev/null; pkill -x swayidle; rm -f ~/.config/w31/{{saver,power,colors}}.ini; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); rm -f ~/tecla; app t1 foot sh -c 'cat > ~/tecla'; waitwin 1; sleep .4"); move(800, 900)
for k in ('blank', 'stars', 'marquee', 'lines'):
    sh(f'app sv w31-saver --test saver.name={k}'); check(f'{k}: cobre a tela', until(lambda: on() and covered(), 3)); time.sleep(1.2); shot('protetor-' + k); im = grab(); a = len(im.getcolors(1 << 21)); time.sleep(.3); b = grab().tobytes() != im.tobytes()
    check(f'{k}: ' + ('tudo preto' if k == 'blank' else 'se mexe'), (a == 1 and not b) if k == 'blank' else (a > 1 and b), (a, b))
    if k == 'stars': t = sh('p=$(pgrep -x w31-saver); a=$(cut -d" " -f14,15 /proc/$p/stat); sleep 2; b=$(cut -d" " -f14,15 /proc/$p/stat); set -- $a $b; echo $((($3 + $4 - $1 - $2) / 2))').strip(); print(f'CPU do campo de estrelas: {t}% (com verificacao de memoria ligada)')
    if k == 'lines': move(801, 901); time.sleep(.3); check('um tremor do mouse nao tira', on()); move(840, 860); check('mexer o mouse tira', until(lambda: not on(), 2))
    else: key('x'); check(f'{k}: uma tecla tira', until(lambda: not on(), 2))
time.sleep(.3); key('y', 'ret'); time.sleep(.3); r = sh('cat ~/tecla').strip(); check('a tecla que acorda nao vai para o programa, e o foco volta', r == 'y', r)
sh('w31-saver --stop; w31-saver --lock'); check('sem protetor, --lock avisa que nao ha', sh('w31-saver --lock; echo $?').strip() == '1')
sh('app sv w31-saver --test; sleep .8; app sv2 w31-saver --test; sleep .4'); check('um de cada vez', sh('pgrep -xc w31-saver').strip() == '1'); sh('w31-saver --stop'); check('--stop tira', not on())
# Painel: escolher, opcoes, testar, gravar
w = ctl('desktop'); shot('protetor-painel0'); click(w.x + 120, w.y + 371); time.sleep(.2); key('home', 'down', 'down', 'down', 'ret'); time.sleep(.4); click(w.x + 298, w.y + 405); time.sleep(.6); d = st().focus; shot('protetor-opcoes'); check('opcoes do letreiro', d and d.title == 'Marquee Setup', st())
key('ctrl-a'); typ('Volto logo'); key('ret'); time.sleep(.4); click(w.x + 180, w.y + 405); time.sleep(.2); key('home', 'ret'); click(w.x + 40, w.y + 433); time.sleep(.3); shot('protetor-painel'); click(w.x + 298, w.y + 371); check('Testar mostra sem gravar', until(on, 3) and not cfg('saver.ini'), cfg('saver.ini')); time.sleep(.8); shot('protetor-teste'); key('spc'); until(lambda: not on(), 2); time.sleep(.3)
check('e nao pede senha', not locked()); click(w.x + 420, w.y + 27); time.sleep(1); c = cfg('saver.ini'); check('gravado', all(x in c for x in ('name = marquee', 'delay = 1', 'password = 1', 'text = Volto logo')), c); i = sh('tr "\\0" " " < /proc/$(pgrep -x swayidle)/cmdline'); check('o relogio de ociosidade ja usa', 'timeout 60 w31-saver' in i, i)
# ocioso: "minutos" de 2 segundos
idle = lambda: sh('(W31_MINUTE=2 setsid w31-idle >/dev/null 2>&1 &); sleep .3')
sh('printf "lock = 0\\nscreen-off = 0\\n" > ~/.config/w31/power.ini'); ini('[saver]\nname = lines\ndelay = 1'); idle(); check('ocioso: aparece sozinho', until(on, 5)); time.sleep(.6); key('z'); check('sem senha: volta direto', until(lambda: not on(), 2) and not locked())
ini('[saver]\nname = lines\ndelay = 1\npassword = 1'); idle(); check('com senha: aparece', until(on, 5)); time.sleep(.8); check('e a tela esta trancada por baixo', until(lambda: 'locked' in sh('cat $XDG_RUNTIME_DIR/w31-saver.pid'), 2), sh('cat $XDG_RUNTIME_DIR/w31-saver.pid')); key('z'); check('ao voltar pede a senha', until(locked, 4)); time.sleep(.5); check('sem mostrar a area de trabalho', count(grab(), TEAL) in (0, 1600 * 1000) or locked()); sh('pkill -x swayidle'); key(*PW, 'ret'); check('a senha abre', until(lambda: not locked()))
# trancar por baixo de um protetor que ja esta na tela (o prazo do bloqueio e maior)
sh('printf "lock = 2\\nscreen-off = 0\\n" > ~/.config/w31/power.ini'); ini('[saver]\nname = stars\ndelay = 1'); time.sleep(.5); idle(); until(on, 5); check('primeiro so o protetor', 'showing' in sh('cat $XDG_RUNTIME_DIR/w31-saver.pid')); check('depois tranca sem sair da animacao', until(lambda: 'locked' in sh('cat $XDG_RUNTIME_DIR/w31-saver.pid'), 5) and on() and not locked()); shot('protetor-trancado'); key('z'); check('e pede a senha', until(locked, 4)); time.sleep(.5); sh('pkill -x swayidle'); key(*PW, 'ret'); check('que abre', until(lambda: not locked()))
# o protetor trancado morre: a tela continua trancada
ini('[saver]\nname = stars\ndelay = 1\npassword = 1'); sh('app sv w31-saver; sleep 1; pkill -KILL -x w31-saver'); time.sleep(.5); check('morreu trancado: nada aparece', sh('timeout 3 grim -t ppm - | tail -c 3000 | tr -d "\\000" | wc -c').strip() == '0'); key('meta_l-l'); check('Super+L chama o bloqueador', until(locked)); time.sleep(.5); key(*PW, 'ret'); check('e a senha abre de novo', until(lambda: not locked()))
# dois monitores: river aninhado, sem tela
sh('''systemctl --user stop app-dois 2>/dev/null; rm -rf ~/rt2; mkdir -pm700 ~/rt2/cfg/w31
app dois env XDG_RUNTIME_DIR=$HOME/rt2 XDG_CONFIG_HOME=$HOME/rt2/cfg WAYLAND_DISPLAY= DISPLAY= WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=2 WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman river -c w31-wm; sleep 2''')
r = sh('export XDG_RUNTIME_DIR=~/rt2 WAYLAND_DISPLAY=wayland-1 XDG_CONFIG_HOME=~/rt2/cfg; (w31-saver --test saver.name=blank >/dev/null 2>&1 &); sleep 1.2; for o in HEADLESS-1 HEADLESS-2; do grim -o $o -t ppm - | tail -c +17 | tr -d "\\000" | wc -c; done; w31-saver --stop').split(); check('cobre os dois monitores', r == ['0', '0'], r); sh('systemctl --user stop app-dois; rm -rf ~/rt2 ~/tecla'); restore(); finish()
