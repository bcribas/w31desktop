# Barra: posicao, arrastar, atalhos, avisos, bandeja, volume, calendario.
from lib import *
def bar(): l = [x for x in sh('w31ctl list').splitlines() if x.startswith('bar ')]; return tuple(map(int, l[0].split()[1:])) if l else None
sh('pkill -x mako; killapps; w31ctl desktop 1; rm -f ~/.config/w31/bar.pos ~/.config/w31/bar.ini; pkill -x w31-bar; sleep 2; w31ctl win-minimize $(idof w31-progman)')
for _ in range(20): # os icones de rede e volume chegam aos poucos
    b = bar(); time.sleep(.25)
    if b and b == bar(): break
time.sleep(.5); b = bar(); check('barra no canto superior direito', b and b[0] + b[2] == 1600 - 38 and b[1] == 0 and b[3] == 20, b); shot('barra'); sh('w31ctl win-restore $(idof progman); w31ctl win-maximize $(idof progman); sleep .4'); shot('barra-max'); sh('w31ctl win-restore $(idof progman); w31ctl win-minimize $(idof progman)')
drag(b[0] + 5, b[1] + 10, b[0] - 595, b[1] + 415); c = bar(); check('arrasta pela alca', c and abs(c[0] - b[0] + 600) < 3 and abs(c[1] - 405) < 3, (b, c))
drag(c[0] + 5, c[1] + 10, 1596, 16); d = bar(); check('gruda na borda', d[0] + d[2] == 1600, d)
x, y, w, h = d
click(x + 11 + 33, y + 10); s = wait(lambda s: any('irefox' in v.app for v in s.wins), 8); check('atalho abre o Firefox', any('irefox' in v.app for v in s.wins), s); time.sleep(1.5)
check('barra nao rouba o foco', st().focus and 'irefox' in st().focus.app, st())
sh('w31ctl desktop next'); click(x + 11 + 33, y + 10); time.sleep(.3); s = st(); check('atalho de programa aberto vai ate ele', s.cur == 1 and len([v for v in s.wins if 'irefox' in v.app]) == 1, s)
move(800, 800); sh('''notify-send -a Telegram -h string:desktop-entry:org.telegram.desktop "Maria" "Oi! Voce viu o <b>e-mail</b> &amp; o anexo que mandei ontem? Me avisa quando puder olhar, por favor."
rm -f ~/acao.txt; app n1 sh -c 'notify-send -u critical -A sim=Responder -A nao=Ignorar "Bateria" "Acao necessaria" > ~/acao.txt'; sleep .6'''); shot('avisos')
y2 = None
from PIL import Image
im = Image.open(ROOT + '/tests/out/avisos.png').convert('RGB')
# acha o botao "Responder" pela borda do segundo aviso (titulo vinho)
ys = [j for j in range(1000) if im.getpixel((1580, j)) == (0x80, 0, 0)]
if ys:
    top = ys[0]; cinza = [j for j in range(top + 30, min(top + 160, 999)) if im.getpixel((1310, j)) == (0xC0, 0xC0, 0xC0)]
    if cinza: click(1310, cinza[len(cinza) // 2]); time.sleep(.4)
check('acao do aviso chega ao programa', sh('cat ~/acao.txt').strip() == 'sim', sh('cat ~/acao.txt'))
x, y, w, h = bar()
sh('app tg Telegram'); s = wait(lambda s: any('elegram' in v.app for v in s.wins), 8); time.sleep(2.5); b2 = bar(); shot('barra-bandeja'); check('icone do Telegram na bandeja', b2[2] > w or sh('busctl --user get-property org.kde.StatusNotifierWatcher /StatusNotifierWatcher org.kde.StatusNotifierWatcher RegisteredStatusNotifierItems').split()[1] != '0', (w, b2))
print(sh('busctl --user get-property org.kde.StatusNotifierWatcher /StatusNotifierWatcher org.kde.StatusNotifierWatcher RegisteredStatusNotifierItems; wpctl get-volume @DEFAULT_AUDIO_SINK@'))
x, y, w, h = bar()
click(x + w - 20, y + 10); time.sleep(.4); shot('calendario'); key('esc'); click(700, 990)
# posicoes contadas da direita: relogio, rede, volume, bandeja
key('esc'); time.sleep(.6); sh('killapps; app t1 foot; waitwin 1; sleep .3'); x, y, w, h = bar(); d = x + 11 + 5 * 22 + 6 + 15
click(d, y + 10, 'right'); time.sleep(.2); key('2'); check('menu de desktops pelo teclado', wait(lambda s: s.cur == 2).cur == 2); sh('w31ctl desktop 1')
click(x + w - 20, y + 10); time.sleep(.3); key('esc'); time.sleep(.7); key(*'touch', 'spc', *'voltou', 'ret'); time.sleep(.3); check('teclado volta para a janela', sh('ls ~/voltou').strip() != ''); sh('rm -f ~/voltou')
click(x + 5, y + 10, 'right'); time.sleep(.2); key('c'); s = wait(lambda s: s['w31-bar-setup'] and s['w31-bar-setup'].w, 4); q = s['w31-bar-setup']; time.sleep(.3); shot('personalizar'); check('Personalizar abre no meio da tela', q and abs(q.x + q.w / 2 - 800) < 3, s)
if q: # tira o primeiro atalho e leva o segundo para a direita, pelo teclado e pelo mouse
    click(q.x + 400, q.y + 41); click(q.x + 252, q.y + 107); time.sleep(.3); n = bar(); check('tirar um atalho encolhe a barra', n[2] == w - 22, (w, n)); click(q.x + 458, q.y + 261); time.sleep(.3)
    check('fica gravado', sh('grep -c ^item ~/.config/w31/bar.ini').strip() == '4', sh('cat ~/.config/w31/bar.ini'))
sh('rm -f ~/.config/w31/bar.ini'); finish()
