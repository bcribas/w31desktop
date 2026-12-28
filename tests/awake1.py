# Video tocando, apresentacao: quem pede para a tela nao apagar e atendido; e quando para, fecha ou cai, tudo volta ao normal
# limite: 300 segundos
from lib import *
on = lambda: bool(sh('pgrep -x w31-saver').strip())
def idle(): sh('w31-saver --stop; pkill -x swayidle; (W31_MINUTE=2 setsid w31-idle >/dev/null 2>&1 &); sleep .3'); move(400, 500); move(410, 510) # "minutos" de 2 s: o protetor entra aos 2
def stays(t=5): # o protetor nao aparece
    e = time.time() + t
    while time.time() < e:
        if on(): return False
        time.sleep(.3)
    return True
def holder(name, path, iface, *extra): # um programa que pede e fica no ar; obedece ao que se escreve em ~/pede
    sh(rf'''rm -f ~/pede ~/pediu; cat > ~/pede.py <<'FIM'
import dbus, os, time
h = os.path.expanduser('~/'); b = dbus.SessionBus(); o = dbus.Interface(b.get_object('{name}', '{path}'), '{iface}')
c = o.Inhibit('teste', 'video')
open(h + 'pediu', 'w').write(str(c))
while not os.path.exists(h + 'pede'): time.sleep(.1)
o.UnInhibit(c); time.sleep(60)
FIM
app pede python3 ~/pede.py; for i in $(seq 30); do [ -s ~/pediu ] && break; sleep .1; done''')
backup(); sh("killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); printf '[saver]\\nname = stars\\ndelay = 1\\n' > ~/.config/w31/saver.ini; printf 'lock = 0\\nscreen-off = 0\\n' > ~/.config/w31/power.ini"); until(bar, 10); time.sleep(1)
SS = ('org.freedesktop.ScreenSaver', '/org/freedesktop/ScreenSaver', 'org.freedesktop.ScreenSaver')
try:
    idle(); check('sem ninguem pedindo, o protetor entra', until(on, 5))
    holder(*SS); idle(); check('um programa pediu: nao entra', stays()); sh('touch ~/pede'); check('desfez o pedido, sem fechar: entra', until(on, 5))
    holder('org.freedesktop.ScreenSaver', '/ScreenSaver', SS[2]); idle(); check('pelo outro caminho (/ScreenSaver), igual', stays(4)); sh('systemctl --user kill -s KILL app-pede'); check('o programa caiu sem desfazer: entra', until(on, 5))
    holder(*SS); sh('busctl --user call org.freedesktop.ScreenSaver /org/freedesktop/ScreenSaver org.freedesktop.ScreenSaver UnInhibit u $(cat ~/pediu)'); idle(); check('ninguem desfaz o pedido de outro', stays(4))
    # com a tela trancada pela pessoa ninguem assiste a nada
    PW = 'teste31'; sh(f"echo dev:{PW} | sudo chpasswd 2>/dev/null; printf 'lock = 0\\nscreen-off = 2\\n' > ~/.config/w31/power.ini; printf '[saver]\\nname = none\\n' > ~/.config/w31/saver.ini"); idle(); time.sleep(5.5); a = sh('ls $XDG_RUNTIME_DIR/w31-dark 2>/dev/null').strip(); sh('w31-lock >/dev/null 2>&1'); dark = until(lambda: sh('ls $XDG_RUNTIME_DIR/w31-dark 2>/dev/null').strip(), 9); check('com o video, a tela nao apaga; trancada a mao, apaga', not a and dark, (a, dark))
    key('shift'); time.sleep(1.5); key(*PW, 'ret'); check('e destranca', until(lambda: not sh('pgrep -x swaylock').strip(), 6)); sh("w31-idle --on; systemctl --user stop app-pede; printf 'lock = 0\\nscreen-off = 0\\n' > ~/.config/w31/power.ini; printf '[saver]\\nname = stars\\ndelay = 1\\n' > ~/.config/w31/saver.ini")
    sh('app sd systemd-inhibit --what=idle --who=teste --why=video sleep 300; sleep .5'); idle(); check('systemd-inhibit --what=idle tambem vale', stays()); sh('systemctl --user stop app-sd'); check('e solta', until(on, 5))
    # pelo portal: programas em Flatpak e GTK
    sh(r'''cat > ~/portal.py <<'FIM'
import dbus, time
b = dbus.SessionBus(); o = dbus.Interface(b.get_object('org.freedesktop.portal.Desktop', '/org/freedesktop/portal/desktop'), 'org.freedesktop.portal.Inhibit')
o.Inhibit('', dbus.UInt32(8), {'reason': 'video'}); time.sleep(300)
FIM
app portal python3 ~/portal.py; sleep 2'''); idle(); check('pelo portal (Flatpak, GTK)', stays()); sh('systemctl --user stop app-portal'); check('e solta tambem', until(on, 6))
    # o caso pedido: o Firefox com um video
    pagina = '''<body style=background:gold><video id=v autoplay muted loop width=640 height=360></video><canvas id=c width=640 height=360 hidden></canvas><script>const g=c.getContext('2d');setInterval(()=>{g.fillStyle='hsl('+Date.now()/20%360+',90%,50%)';g.fillRect(0,0,640,360)},50);v.srcObject=c.captureStream(20);v.play();onkeydown=e=>{if(e.key=='p')v.paused?v.play():v.pause()}</script>'''
    sh(f'''w31-saver --stop; cat > ~/v.html <<'FIM'
{pagina}
FIM
rm -rf ~/fxp; mkdir ~/fxp; echo 'user_pref("browser.shell.checkDefaultBrowser", false); user_pref("browser.aboutwelcome.enabled", false); user_pref("datareporting.policy.dataSubmissionEnabled", false);' > ~/fxp/user.js
app fx firefox --profile ~/fxp file://$HOME/v.html; waitwin 1; sleep 6'''); idle(); shot('video'); check('Firefox com video: o protetor nao entra', stays(8)); time.sleep(.3)
    sh('w31ctl win-focus $(idof irefox)'); time.sleep(.3); key('f11'); time.sleep(1); idle(); check('em tela cheia, com a barra escondida, tambem nao', stays(5)); shot('video-cheio'); key('f11'); time.sleep(1)
    sh('w31ctl win-focus $(idof irefox)'); time.sleep(.4); key('p'); idle(); check('video em pausa: entra', until(on, 12)); sh('w31-saver --stop'); time.sleep(.5); sh('w31ctl win-focus $(idof irefox)'); time.sleep(.4); key('p'); time.sleep(2); idle(); check('tocando de novo: nao entra', stays(5)); sh('systemctl --user stop app-fx'); check('Firefox fechado: entra', until(on, 8)); sh('w31-saver --stop')
    holder(*SS); sh('pkill -x w31-bar; sleep 3'); idle(); check('a barra reiniciou: o relogio volta a contar, nada fica preso', until(on, 6))
finally: sh('w31-saver --stop; pkill -x swayidle; for u in pede sd portal fx; do systemctl --user stop app-$u; done; killapps; rm -rf ~/fxp ~/v.html ~/pede ~/pediu ~/pede.py ~/portal.py'); restore()
finish()
