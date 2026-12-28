# Sons: eventos, dialogo Som, desligar, inicio da sessao; e se sai som de verdade
from lib import *
backup(); sh('rm -f ~/.config/w31/{sounds,bar}.ini; w31ctl desktop 1; killapps; pactl load-module module-null-sink sink_name=ouvido >/dev/null; pactl set-default-sink ouvido; pactl set-sink-volume ouvido 100%; pactl set-sink-mute ouvido 0; sleep .5')
n = int(sh("timeout 3 parec -d ouvido.monitor --raw > ~/ouvi.raw & sleep .6; w31-sound asterisk; wait; tr -d '\\000' < ~/ouvi.raw | wc -c; rm -f ~/ouvi.raw").strip() or 0); check('sai som de verdade', n > 2000, n)
check('aviso de programa', (h := heard('notify-send ola')) == ['knock.wav'], h); check('programa que pede silencio', (h := heard('notify-send -h boolean:suppress-sound:true ola')) == [], h)
sh('printf "[notify]\\nquiet = 1\\n" > ~/.config/w31/bar.ini; sleep .5'); check('nao perturbe cala', (h := heard('notify-send ola')) == [], h); sh('rm -f ~/.config/w31/bar.ini; sleep .5')
check('rajada: um som so', (h := heard('for i in 1 2 3 4 5; do notify-send ola$i; done')) == ['knock.wav'], h)
# dialogo
w = ctl('sounds'); check('abre', w and w.title == 'Sound', w); shot('som'); 
def test_btn(): return heard('sleep 1.2', 2) # (o clique vem de fora, no meio)
import threading
threading.Timer(.9, lambda: key('alt-t')).start(); h = heard('sleep 1.5', 2.5); check('Testar toca o do evento', h == ['fanfare.wav'], h)
key('alt-e', 'home', 'down', 'down'); time.sleep(.2); key('alt-f', 'home'); time.sleep(.2); shot('som2'); key('ret'); time.sleep(.5); c = cfg('sounds.ini'); check('nenhum som no aviso', 'notify = none' in c and 'start = fanfare.wav' in c, c); check('vale na hora', (h := heard('notify-send ola')) == [], h)
w = ctl('sounds'); key('alt-n', 'esc'); time.sleep(.4); check('Cancelar nao grava', 'enabled = 1' in cfg('sounds.ini'), cfg('sounds.ini')); w = ctl('sounds'); key('alt-n', 'ret'); time.sleep(.5); check('desligar tudo', 'enabled = 0' in cfg('sounds.ini') and heard('w31-sound question') == [], cfg('sounds.ini'))
sh('rm -f ~/.config/w31/sounds.ini'); w = ctl('sound'); check('o volume continua no lugar', w and w.title == 'Volume', w); key('esc')
h = heard('w31ctl quit', 2); shot('som-sair'); check('sair pergunta com som', h == ['question.wav'], h); key('esc'); time.sleep(.3)
r = subprocess.run(SSH + ['bash ~/w31/tests/guest-session.sh >/dev/null 2>&1 & for i in $(seq 400); do pgrep -af "^(pw-play|paplay) "; sleep .03; done | sort -u; wait'], capture_output=True, text=True).stdout; check('a sessao comeca com som', 'fanfare.wav' in r, r)
restore(); sh('pactl unload-module module-null-sink'); finish()
