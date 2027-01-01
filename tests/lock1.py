# Bloqueio (Super+L e por inatividade), monitor desligado/ligado, senha de administrador.
from lib import *
PW = 'teste31'
hang_up(); time.sleep(1) # um ssh mais antigo que a sessao (a suite anterior a reiniciou) passa por "a sessao" da pessoa, e o polkit nao acha quem mostre a janela de senha
sh(f'echo dev:{PW} | sudo chpasswd; sudo passwd -u dev; echo root:{PW} | sudo chpasswd; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); app t1 foot; waitwin 1; sleep .4')
def locked(): return bool(sh('pgrep -x swaylock').strip())
def until(f, t=5):
    e = time.time() + t
    while not f() and time.time() < e: time.sleep(.15)
    return f()
key('meta_l-l'); check('Super+L bloqueia', until(locked)); time.sleep(.8); shot('bloqueio')
sh('notify-send segredo "nao pode aparecer"'); key('meta_l-p'); key('alt-f4'); time.sleep(.4); shot('bloqueio2'); s = st()
check('atalhos nao funcionam bloqueado', len(s.wins) == 1 and any('m' in w.fl for w in s.all if w.app == 'w31-progman'), s.all)
key(*'errada1', 'ret'); time.sleep(2.5); check('senha errada nao abre', locked())
key(*PW, 'ret'); check('senha certa abre', until(lambda: not locked())); time.sleep(.3); s = st(); check('foco volta para a janela', s.focus and s.focus.app == 'foot', s)
sh('app idle swayidle -w timeout 2 w31-lock'); time.sleep(.3); check('inatividade bloqueia', until(locked, 6)); time.sleep(.5); key(*PW, 'ret'); until(lambda: not locked()); sh('systemctl --user stop app-idle')
time.sleep(.4); key('meta_l-l'); until(locked); time.sleep(.5); sh('pkill -KILL -x swaylock'); time.sleep(.5); check('bloqueador morto: continua trancado', sh('timeout 3 grim -t ppm - | tail -c 3000 | tr -d "\\000" | wc -c').strip() == '0')
key('meta_l-l'); check('Super+L chama outro bloqueador', until(locked)); time.sleep(.6); key(*PW, 'ret'); check('e a senha abre', until(lambda: not locked())); time.sleep(.4)
sh("wlopm --off '*'"); a = sh('wlopm'); sh("w31-lock --wake"); b = sh('wlopm'); check('monitor desliga e liga', 'off' in a and ' on' in b and 'off' not in b, (a, b)); time.sleep(.5)
# na primeira vez o GTK demora a dizer que ela tem tamanho fixo: so entao vai para o centro
sh("rm -f ~/pk.txt; app pk sh -c 'pkexec id > ~/pk.txt'"); meio = lambda s: any('polkit' in w.app and w.w and abs(w.x + w.w / 2 - 800) < 3 and abs(w.y + w.h / 2 - 500) < 3 for w in s.wins); s = wait(meio, 8); check('centralizada', meio(s), s); time.sleep(.6); shot('polkit'); check('janela de senha de administrador', any('polkit' in w.app for w in s.wins), s)
key(*PW, 'ret'); time.sleep(1); o = sh('cat ~/pk.txt'); check('autoriza', 'uid=0' in o, o)
finish()
