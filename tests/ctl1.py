# Painel de Controle: cores, ponteiro, area de trabalho, avisos e relogio. Confere o arquivo gravado e o efeito.
from lib import *
import io
from PIL import Image
cfg = lambda f: sh(f'cat ~/.config/w31/{f} 2>/dev/null')
sh('[ -d ~/w31bak ] && { rm -rf ~/.config/w31; mv ~/w31bak ~/.config/w31; }; mkdir -p ~/w31bak && cp -a ~/.config/w31/. ~/w31bak/; cd ~/.config/w31 && rm -f wm.ini colors.ini bar.ini schemes.ini pointer.ini power.ini session.ini night.ini displays.ini; rm -rf ~/.local/share/icons/w31-pointer; w31ctl desktop 1; killapps; w31ctl reload')
def grab(): return Image.open(io.BytesIO(subprocess.run(SSH + ['. ~/w31/tests/env.sh; grim -'], capture_output=True).stdout)).convert('RGB')
def ctl(what=''):
    global w
    sh('systemctl --user stop app-ctl; app ctl w31-control ' + what); w = wait(lambda s: s['w31-control'] and s['w31-control'].w, 6)['w31-control']; time.sleep(.6); return w
P = lambda x, y: (w.x + x, w.y + y)
def gone(): return not wait(lambda s: not s['w31-control'], 3)['w31-control']
def typ(t):
    for c in t: key({' ': 'spc', '-': 'minus', '/': 'slash', '.': 'dot'}.get(c, c))
# janela principal
ctl(); check('abre a janela de icones', w and w.w == 536, w)
key('n'); time.sleep(.2); key('ret'); s = wait(lambda s: len(s.wins) == 2); check('letra e Enter abrem o assunto', len(s.wins) == 2 and s.wins[-1].title in ('Network', 'Notifications'), s); key('esc'); wait(lambda s: len(s.wins) == 1)
sh('app ctl2 w31-control'); time.sleep(.8); check('uma instancia so', len(st().wins) == 1, st()); key('alt-f4'); check('fecha', gone())
# cores: escolher um esquema pela lista e aplicar ao vivo
ctl('color'); key('m', 'ret'); time.sleep(.2); shot('ctl-cores'); ok = gone(); time.sleep(.8)
c = cfg('colors.ini'); check('esquema gravado', ok and 'title = 204080' in c, c)
im = grab(); check('fundo da tela mudou na hora', im.getpixel((800, 990)) == (0, 0, 0x20), im.getpixel((800, 990)))
check('tema GTK refeito com as cores', '#404048' in sh('cat $XDG_RUNTIME_DIR/w31-theme/gtk4/*.css') and '{' + 'button-face}' not in sh('cat $XDG_RUNTIME_DIR/w31-theme/*/*.css'))
ctl('color'); key('home', 'ret'); gone(); time.sleep(.5); check('volta ao classico', grab().getpixel((800, 990)) == (0, 128, 128))
# ponteiro colorido
ctl('pointer'); key('home'); time.sleep(.2); click(*P(200, 91)); time.sleep(.2); key('home', 'down', 'down', 'ret'); time.sleep(.3); shot('ctl-ponteiro'); click(*P(398, 27)); ok = gone()
c = cfg('wm.ini'); check('tema do ponteiro gravado', ok and 'cursor-theme = w31-pointer' in c and 'fill = FF0000' in cfg('pointer.ini'), c + cfg('pointer.ini'))
n = sh('cd ~/.local/share/icons/w31-pointer/cursors && ls | wc -l; file -L default text; python3 -c "import struct;d=open(\'default\',\'rb\').read();print(struct.unpack(\'<4sIII\',d[:16]))"'); check('cursores no formato Xcursor', n.count('Xcursor data') == 2 and int(n.split()[0]) > 60, n)
move(800, 500); time.sleep(.3); r = subprocess.run(SSH + ['. ~/w31/tests/env.sh; grim -c -'], capture_output=True).stdout; im = Image.open(io.BytesIO(r)).convert('RGB').crop((795, 495, 825, 525)); check('o ponteiro ficou vermelho na tela', sum(n for n, p in im.getcolors() if p == (255, 0, 0)) > 30, im.getcolors())
# area de trabalho: padrao
ctl('desktop'); click(*P(120, 181)); time.sleep(.2); key('home', 'down', 'ret'); time.sleep(.2); shot('ctl-mesa'); click(*P(418, 27)); gone(); time.sleep(.6)
im = grab().crop((400, 900, 416, 916)); check('padrao 50% no fundo', sorted(n for n, c in im.getcolors()) == [128, 128], im.getcolors())
sh('rm -rf ~/.config/w31/wm.ini; w31ctl reload')
# avisos
ctl('notifications'); time.sleep(.3); click(*P(22, 21)); key('ret'); gone(); time.sleep(.4); sh('notify-send teste corpo'); time.sleep(.5); check('nao perturbe vale na hora', 'quiet = 1' in cfg('bar.ini') and 'w31-notify' not in sh('w31ctl list'), cfg('bar.ini'))
im = grab(); check('nenhum aviso na tela', im.getpixel((1500, 60)) == (0, 128, 128), im.getpixel((1500, 60)))
# relogio da barra
ctl('datetime'); time.sleep(.8); click(*P(270, 347)); time.sleep(.2); key('end', 'ret'); shot('ctl-data'); click(*P(484, 27)); gone(); time.sleep(.5); check('formato do relogio', 'clock = %Y-%m-%d %H:%M' in cfg('bar.ini'), cfg('bar.ini')); check('a barra ficou mais larga', int(re.search(r'^bar \d+ \d+ (\d+)', sh('w31ctl list'), re.M)[1]) > 300)
sh('systemctl --user stop app-ctl; rm -rf ~/.config/w31; mv ~/w31bak ~/.config/w31; w31ctl reload; (setsid w31-idle >/dev/null 2>&1 &)')
finish()
