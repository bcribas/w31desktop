# Painel de Controle: atalhos, arranjos de janelas, teclado e energia. Confere o arquivo gravado e o efeito.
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
# atalhos: mudar, conflito, desligar, comando novo
ctl('shortcuts'); click(*P(400, 25)); typ('cascade'); time.sleep(.3); click(*P(200, 55)); click(*P(520, 77)); time.sleep(.5); shot('ctl-captura')
key('meta_l-shift-k'); time.sleep(.3); s = st(); check('atalhos do WM soltos durante a captura', len(s.wins) == 2, s); key('ret'); time.sleep(.6); shot('ctl-atalhos')
c = cfg('wm.ini'); check('atalho novo gravado e o antigo desligado', 'Super+Shift+k = arrange cascade' in c and 'Super+c = none' in c, c)
key('esc'); gone()
sh('app a foot; app b foot; app c foot'); waited = wait(lambda s: len(s.wins) == 3, 6); time.sleep(.5)
key('meta_l-t'); time.sleep(.5); s = st(); a = sorted((v.x, v.y, v.w, v.h) for v in s.wins); check('Super+T arruma lado a lado sem sobrepor', len(a) == 3 and all(p[0] + p[2] <= q[0] or q[0] + q[2] <= p[0] or p[1] + p[3] <= q[1] or q[1] + q[3] <= p[1] for i, p in enumerate(a) for q in a[i + 1:]), a); shot('ctl-ladoalado')
p = next(v for v in s.all if v.app == 'w31-progman'); sh('w31ctl win-focus ' + p.id); time.sleep(.3); key('meta_l-t'); time.sleep(.5); s = st(); todas = sorted((v.x, v.y, v.w, v.h) for v in s.all); check("o Program Manager entra no arranjo e nao tapa ninguem", len(todas) == 4 and all(p[0] + p[2] <= q[0] or q[0] + q[2] <= p[0] or p[1] + p[3] <= q[1] or q[1] + q[3] <= p[1] for i, p in enumerate(todas) for q in todas[i + 1:]), s.all); a = sorted((v.x, v.y, v.w, v.h) for v in s.wins)
key('meta_l-shift-k'); time.sleep(.5); b = sorted((v.x, v.y) for v in st().wins); check('o atalho novo poe em cascata', len({y - x for x, y in b}) == 1 and len({x for x, y in b}) == 3, b)
key('meta_l-z'); time.sleep(.5); check('Super+Z desfaz o arranjo', sorted((v.x, v.y, v.w, v.h) for v in st().wins) == a, st())
sh('w31ctl win-focus ' + st().wins[0].id); time.sleep(.3); key('meta_l-shift-2'); s = wait(lambda s: any(v.desk == 2 for v in s.wins)); check('Super+Shift+2 leva a janela ao desktop 2', sum(v.desk == 2 for v in s.wins) == 1, s); sh('w31ctl desktop 1')
key('meta_l-d'); time.sleep(.4); m = st(); key('meta_l-d'); time.sleep(.4); n = st(); check('Super+D mostra a mesa e de novo devolve', all('m' in v.fl for v in m.wins if v.desk == 1) and not any('m' in v.fl for v in n.wins if v.desk == 1), (m, n)); sh('killapps')
# energia
ctl('power'); key('home', 'down', 'down', 'ret'); gone(); time.sleep(.8); check('bloqueio em 2 minutos', 'lock = 2' in cfg('power.ini') and 'timeout 120 w31-saver --lock || w31-lock' in sh('pgrep -af swayidle') and sh('pgrep -xc swayidle').strip() == '1', cfg('power.ini') + sh('pgrep -af swayidle'))
# teclado: acrescentar brasileiro
ctl('keyboard'); click(*P(310, 43)); time.sleep(.4); typ('portuguese (bra'.replace('(', '')[:10]); time.sleep(.3); shot('ctl-layout'); key('ret'); time.sleep(.3); click(*P(424, 27)); gone(); time.sleep(.6)
c = cfg('wm.ini'); check('segundo layout gravado', re.search(r'xkb-layout = us,\w+', c), c); l = sh('w31ctl list | grep ^layout; true'); key('meta_l-shift-spc'); time.sleep(.4); l2 = sh('w31ctl list | grep ^layout; true'); check('Super+Shift+Espaco troca o layout', l.split()[1:3] == ['1', '2'] and l2.split()[1] == '2', (l, l2)); shot('ctl-fim')
sh('systemctl --user stop app-ctl; rm -rf ~/.config/w31; mv ~/w31bak ~/.config/w31; w31ctl reload; (setsid w31-idle >/dev/null 2>&1 &); w31ctl win-at $(idof w31-progman) 5 24 820 560')
finish()
