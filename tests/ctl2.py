# Painel de Controle: monitores (testar e voltar atras), papel de parede, idioma, programas padrao, luz noturna
from lib import *
import io
from PIL import Image
cfg = lambda f: sh(f'cat ~/.config/w31/{f} 2>/dev/null')
sh('[ -d ~/w31bak ] && { rm -rf ~/.config/w31; mv ~/w31bak ~/.config/w31; }; mkdir -p ~/w31bak && cp -a ~/.config/w31/. ~/w31bak/; cd ~/.config/w31 && rm -f wm.ini colors.ini displays.ini night.ini session.ini; rm -f ~/.config/w31-mimeapps.list; w31ctl desktop 1; killapps; w31ctl reload; mkdir -p ~/lab; convert -size 800x500 xc:"#3060A0" ~/lab/azul.jpg')
def grab(): return Image.open(io.BytesIO(subprocess.run(SSH + ['. ~/w31/tests/env.sh; grim -'], capture_output=True).stdout)).convert('RGB')
def ctl(what):
    global w
    sh('systemctl --user stop app-ctl; app ctl w31-control ' + what); w = wait(lambda s: s['w31-control'] and s['w31-control'].w, 6)['w31-control']; time.sleep(.8); return w
def typ(t):
    for c in t: key({' ': 'spc', '-': 'minus', '/': 'slash', '.': 'dot', '~': 'shift-grave_accent'}.get(c, c))
def gone(): return not wait(lambda s: not s['w31-control'], 3)['w31-control']
res = lambda: (re.search(r'(\d+x\d+) px.*current', sh('wlr-randr')) or [0, 'apagado'])[1]
# monitores: outra resolucao, voltar com Esc, depois ficar
r0 = res(); ctl('display'); key('alt-r', 'down', 'alt-a'); time.sleep(1.5); r1 = res(); shot('ctl-monitor'); s = st(); check('aplicar muda e pergunta', r1 != r0 and len(s.wins) == 2, (r0, r1, s)); key('esc'); time.sleep(1.5); check('Esc volta atras', res() == r0 and 'mode' not in cfg('displays.ini'), (res(), cfg('displays.ini')))
key('alt-r', 'down', 'alt-a'); time.sleep(1.5); key('alt-k'); time.sleep(.8); c = cfg('displays.ini'); check('ficar grava', res() == r1 and r1 in c, c)
sh('wlr-randr --output Virtual-1 --mode 1600x1000; sleep 1; w31-control --displays; sleep 1'); check('--displays reaplica', res() == r1, res())
sh('rm ~/.config/w31/displays.ini; systemctl --user stop app-ctl; wlr-randr --output Virtual-1 --mode 1600x1000; sleep 1'); check('volta ao normal', res() == '1600x1000')
ctl('display'); key('alt-r', 'down', 'alt-a'); time.sleep(1.2); t = time.time()
while res() == r1 and time.time() - t < 25: time.sleep(.5)
check('sem resposta, volta sozinho', res() == '1600x1000' and time.time() - t > 8, time.time() - t); key('esc'); sh('systemctl --user stop app-ctl')
# so a frequencia: a mesma resolucao, em outra que nao a primeira da lista
hz = lambda: (re.search(r'px, (\d+\.\d\d).*current', sh('wlr-randr')) or [0, ''])[1]; H60 = 'wlr-randr --output Virtual-1 --mode 1920x1080@60; sleep 1; '
sh(H60); a = hz(); ctl('display'); key('alt-f', 'end', 'alt-a'); time.sleep(1.5); check('a frequencia escolhida vale', (a, res(), hz()) == ('60.00', '1920x1080', '50.00'), (a, res(), hz()))
key('esc'); time.sleep(1.5); check('Esc volta a frequencia de antes', hz() == '60.00', hz()); key('alt-f', 'end', 'alt-a'); time.sleep(1.5); key('alt-k'); time.sleep(.8); c = cfg('displays.ini'); check('ficar grava a frequencia', hz() == '50.00' and '1920x1080@50.000' in c, (hz(), c))
key('esc'); sh('systemctl --user stop app-ctl; ' + H60 + 'w31-control --displays; sleep 1'); check('ao entrar na sessao ela volta', hz() == '50.00', hz()); sh('rm ~/.config/w31/displays.ini; wlr-randr --output Virtual-1 --mode 1600x1000; sleep 1')
# papel de parede em jpg: convertido e na tela
ctl('desktop'); key('alt-b'); time.sleep(.5); typ('/home/dev/lab/azul.jpg'); shot('ctl-papel'); key('ret'); time.sleep(.4); key('ret'); check('fecha', gone()); time.sleep(1.2)
p = grab().getpixel((900, 940)); check('papel de parede JPG na tela', abs(p[0] - 0x30) < 5 and abs(p[2] - 0xA0) < 5, (p, cfg('wm.ini')))
sh('rm ~/.config/w31/wm.ini; w31ctl reload')
# luz noturna
ctl('display'); key('alt-n'); time.sleep(.4); key('alt-w', 'spc') if 0 else key('alt-w'); key('alt-a'); shot('ctl-noite'); key('ret'); time.sleep(.4); c = cfg('night.ini'); check('luz noturna gravada', 'on = 1' in c and 'always = 1' in c, c); key('esc'); sh('rm -f ~/.config/w31/night.ini')
# idioma
ctl('international'); shot('ctl-idioma'); typ('united k'); key('tab', 'down') if 0 else None; time.sleep(.3); shot('ctl-idioma2'); key('esc'); gone()
# programas padrao: so nesta sessao
g = sh('XDG_CURRENT_DESKTOP=GNOME xdg-mime query default text/plain; XDG_CURRENT_DESKTOP=GNOME xdg-mime query default inode/directory'); ctl('programs'); key('alt-x', 'home', 'down'); shot('ctl-programas'); key('ret'); gone(); time.sleep(.3); c = sh('cat ~/.config/w31-mimeapps.list'); m = re.search(r'text/plain *= *(\S+?);?$', c, re.M)
check('programa padrao gravado', bool(m), c); n = sh("XDG_CURRENT_DESKTOP=w31 python3 -c \"from gi.repository import Gio; print(Gio.AppInfo.get_default_for_type('text/plain', False).get_id(), Gio.AppInfo.get_default_for_type('inode/directory', False).get_id())\"").split(); check('vale na sessao', m and n == [m[1], 'w31-fileman.desktop'], (n, c))
check('GNOME continua igual', sh('XDG_CURRENT_DESKTOP=GNOME xdg-mime query default text/plain; XDG_CURRENT_DESKTOP=GNOME xdg-mime query default inode/directory') == g, g)
sh('systemctl --user stop app-ctl; rm -rf ~/.config/w31 ~/.config/w31-mimeapps.list ~/lab; mv ~/w31bak ~/.config/w31; w31ctl reload'); finish()
