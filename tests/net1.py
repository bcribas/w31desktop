# Painel de Controle: Wi-Fi simulado (mac80211_hwsim + hostapd), impressora de verdade no CUPS. Precisa de kernel-modules-internal na VM
from lib import *
sh('w31ctl desktop 1; killapps')
def ctl(what):
    global w
    sh('systemctl --user stop app-ctl; app ctl w31-control ' + what); w = wait(lambda s: s['w31-control'] and s['w31-control'].w, 6)['w31-control']; time.sleep(1); w = st()['w31-control']; return w
def typ(t):
    for c in t: key({' ': 'spc', '-': 'minus', '/': 'slash', '.': 'dot', ':': 'shift-semicolon'}.get(c, c if not c.isupper() else 'shift-' + c.lower()))
print(sh('bash ~/w31/tests/ap.sh; nmcli con delete CasaDoTeste 2>/dev/null; for i in $(seq 40); do nmcli -t -f SSID dev wifi list --rescan no ifname wlan0 | grep Casa && break; sleep .5; done; systemctl is-active ap apdhcp'))
ctl('network'); time.sleep(1.5); shot('net-wifi'); click(w.x + 200, w.y + 62); key('alt-c'); time.sleep(.6); shot('net-senha'); s = st(); check('pede a senha do Wi-Fi', len(s.wins) == 2, s)
typ('errada99'); key('ret'); time.sleep(1); wait(lambda s: len(s.wins) == 2 and 'f' in s.wins[-1].fl, 25); time.sleep(.5); shot('net-errada'); s = st(); check('senha errada pergunta de novo', len(s.wins) == 2, s)
key('ctrl-a'); typ('segredo123'); key('ret'); t = time.time(); r = ''
while time.time() - t < 20 and 'wlan0:connected' not in r: r = sh('nmcli -t -f DEVICE,STATE dev'); time.sleep(.5)
check('conecta', 'wlan0:connected' in r, r); time.sleep(1.5); shot('net-ok'); check('com endereco da rede simulada', '10.9.0.' in sh('ip -4 -br a show wlan0'), sh('ip -4 -br a')); key('esc')
sh('nmcli con delete CasaDoTeste')
# impressora: instalar por endereco, padrao, pagina de teste, remover
sh('systemctl --user stop app-ctl; sudo systemctl start cups; sudo lpadmin -x Teste 2>/dev/null; rm -f ~/papel.prn; systemd-run --user -q --collect --unit=papel sh -c "nc -l 9100 > ~/papel.prn"')
ctl('printers'); time.sleep(.5); key('alt-i'); time.sleep(1); key('alt-a'); key('ctrl-a'); typ('socket://localhost:9100'); key('alt-n'); key('ctrl-a'); typ('Teste'); key('alt-m'); time.sleep(3); shot('net-modelos'); 
key('tab'); typ('generic postscript'); time.sleep(1); key('tab', 'home'); time.sleep(.3); shot('net-instalar'); key('ret'); time.sleep(3); shot('net-instalada'); r = sh('lpstat -v 2>&1'); check('impressora instalada', 'Teste' in r and '9100' in r, r)
key('alt-d'); time.sleep(.8); r = sh('lpstat -d'); check('padrao', 'Teste' in r, r); key('alt-t'); time.sleep(4); shot('net-teste'); n = int(sh('stat -c %s ~/papel.prn 2>/dev/null || echo 0')); check('pagina de teste chega na impressora', n > 1000, (n, sh('lpstat -o; lpstat -p')))
sh('sudo lpadmin -x Teste; systemctl --user stop app-ctl papel; rm -f ~/papel.prn'); finish()
