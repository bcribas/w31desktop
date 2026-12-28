# Painel de Controle: Bluetooth (bluez simulado com dbusmock), som (saidas e um programa tocando), idioma da sessao, atalho restore-all
from lib import *
cfg = lambda f: sh(f'cat ~/.config/w31/{f} 2>/dev/null')
sh('[ -d ~/w31bak ] && { rm -rf ~/.config/w31; mv ~/w31bak ~/.config/w31; }; mkdir -p ~/w31bak && cp -a ~/.config/w31/. ~/w31bak/; rm -f ~/.config/w31/{session,wm}.ini; w31ctl desktop 1; killapps; w31ctl reload')
def ctl(what):
    global w
    sh('systemctl --user stop app-ctl; app ctl w31-control ' + what); w = wait(lambda s: s['w31-control'] and s['w31-control'].w, 6)['w31-control']; time.sleep(1); return w
def typ(t):
    for c in t: key({' ': 'spc'}.get(c, c))
bz = lambda path, iface, prop: sh(f'busctl --system get-property org.bluez {path} org.bluez.{iface} {prop} 2>&1').strip()
A = '/org/bluez/hci0'; D = A + '/dev_11_22_33_44_55_66'
# bluetooth
sh(f'''sudo systemctl stop bluetooth btmock 2>/dev/null; sudo systemd-run -q --collect --unit=btmock python3 -m dbusmock --system --template bluez5; sleep 1.5
sudo busctl --system call org.bluez / org.bluez.Mock AddAdapter ss hci0 w31; sudo busctl --system call org.bluez / org.bluez.Mock AddDevice sss hci0 11:22:33:44:55:66 "Fone de Teste"''')
ctl('bluetooth'); shot('ctl-bt'); check('adaptador simulado no ar', bz(A, 'Adapter1', 'Powered').startswith('b '), sh('sudo journalctl -u btmock -n 5 -o cat --no-pager'))
p0 = bz(A, 'Adapter1', 'Powered'); key('alt-b'); time.sleep(.7); p1 = bz(A, 'Adapter1', 'Powered'); check('liga e desliga', p0 != p1, (p0, p1))
if p1 != 'b true': key('alt-b'); time.sleep(.7)
click(w.x + 100, w.y + 72); key('alt-p'); time.sleep(1.5); shot('ctl-bt2'); check('pareia', bz(D, 'Device1', 'Paired') == 'b true', bz(D, 'Device1', 'Paired')); time.sleep(.5)
# (o simulador nao atualiza a propriedade Connected: pergunta-se a ele tentando de novo)
again = lambda m: sh(f'busctl --system call org.bluez {D} org.bluez.Device1 {m} 2>&1')
r = again('Connect'); check('conecta sozinho depois de parear', 'Already' in r, r); sh(f'sudo busctl --system call org.bluez / org.bluez.Mock ConnectDevice ss hci0 11:22:33:44:55:66'); time.sleep(.8); shot('ctl-bt3')
key('alt-d'); time.sleep(.8); r = again('Disconnect'); check('desconecta', 'Not Connected' in r, r); check('sem avisos sobrando', len(st().wins) == 1, st()); key('esc'); sh('systemctl --user stop app-ctl; sudo systemctl stop btmock')
# som
sh('''pactl load-module module-null-sink sink_name=caixa sink_properties=device.description=Caixa >/dev/null; pactl load-module module-null-sink sink_name=fone sink_properties=device.description=Fone >/dev/null
pactl set-default-sink caixa; pactl set-sink-volume caixa 50%; app toca pacat --client-name=Tocador /dev/zero; sleep .7''')
vol = lambda s: int(re.search(r'(\d+)%', sh(f'pactl get-sink-volume {s}'))[1])
ctl('sound'); shot('ctl-som'); v0 = vol('caixa'); key('alt-o', 'tab', 'right', 'right'); time.sleep(.6); v1 = vol('caixa'); check('volume pela barra', v0 == 50 and v1 > 50, (v0, v1))
key('alt-o', 'end'); time.sleep(.8); d = sh('pactl get-default-sink').strip(); key('home'); time.sleep(.8); e = sh('pactl get-default-sink').strip(); check('troca a saida padrao', d != e, (d, e))
sh('pactl set-default-sink fone; pactl set-sink-volume fone 30%'); time.sleep(1.2); shot('ctl-som2'); check('programa tocando aparece', 'Tocador' in sh('pactl list sink-inputs'))
key('esc'); sh('systemctl --user stop app-ctl app-toca; pactl unload-module module-null-sink')
# restaurar todas as minimizadas
sh('app a w31-control mouse; app b w31-fileman; waitwin 2; sleep .5; for i in $(w31ctl list | grep ^win | grep -v progman | cut -d" " -f2); do w31ctl win-minimize $i; done; sleep .5'); a = [x.fl for x in st().wins]; key('meta_l-shift-d'); time.sleep(.6); b = [x.fl for x in st().wins]
check('Super+Shift+D restaura tudo', all('m' in f for f in a) and len(b) == 2 and not any('m' in f for f in b), (a, b)); sh('killapps')
# idioma: grava, e a proxima sessao nasce nele
ctl('international'); typ('british'); time.sleep(.4); shot('ctl-idioma3'); key('ret'); time.sleep(.8); shot('ctl-idioma4'); key('ret'); c = cfg('session.ini'); check('idioma gravado', 'LANG = en_GB' in c.replace('=', ' = ').replace('  ', ' '), c)
sh('systemctl --user stop app-ctl; sudo pkill -x river'); time.sleep(3)
for i in range(30):
    if sh('w31ctl list').startswith('desk'): break
    time.sleep(.5)
r = sh("tr '\\0' '\\n' < /proc/$(pidof w31-wm)/environ | grep -E '^(LANG|LC_)'"); check('a sessao seguinte usa o idioma', 'LANG=en_GB' in r, r)
sh('rm -rf ~/.config/w31; mv ~/w31bak ~/.config/w31; w31ctl reload'); finish()
