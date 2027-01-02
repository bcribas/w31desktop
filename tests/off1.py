# A tela que apagou por inatividade continua apagada, mesmo que o monitor se desconecte ao dormir e volte em seguida; e acende quando alguem volta
from lib import *
PW = 'teste31'
def sinal(): return sh('cd /sys/class/drm/card*-Virtual-1; cat status enabled dpms').split() # o que o kernel esta mandando ao monitor, e nao o que os programas dizem
acesa = lambda: sinal() == ['connected', 'enabled', 'On']; escura = lambda: sinal()[1:] != ['enabled', 'On']
trancada = lambda: bool(sh('pgrep -x swaylock').strip()); modo = lambda: (re.search(r'(\d+x\d+) px[^\n]*current', sh('wlr-randr')) or ['', ''])[1]
def fica(t): # apagada o tempo todo, olhando dez vezes por segundo
    return sh(f'cd /sys/class/drm/card*-Virtual-1; for i in $(seq {int(t * 10)}); do [ "$(cat enabled dpms | xargs)" = "enabled On" ] && echo acendeu; sleep .1; done').split() == []
def clarao(f): # quantas vezes, olhando a cada 20 ms enquanto f acontece, o kernel mandava imagem ao monitor; e quantas olhou
    sh('app olho bash -c "cd /sys/class/drm/card*-Virtual-1; while :; do cat enabled dpms | xargs; sleep .02; done > ~/olho.txt"; sleep .2'); f(); v = sh('systemctl --user stop app-olho; cat ~/olho.txt; rm ~/olho.txt').splitlines(); return sum(l == 'enabled On' for l in v), len(v)
def cpu(nome, t=2): # ms de processador por segundo
    f = lambda: int(sh(f"awk '{{print $14 + $15}}' /proc/$(pgrep -x {nome})/stat")); a = f(); time.sleep(t); return (f() - a) * 10 / t
river = lambda: sh('pgrep -xo river; grep -ac panic ~/w31.log').split(); camada = lambda: sh('python3 ~/w31/tests/camada.py').strip(); aviso = lambda: count(grab(), (128, 0, 0), (1200, 21, 1600, 300)) # a faixa de um aviso urgente
def abre(): time.sleep(.6); key(*PW, 'ret'); return until(lambda: not trancada(), 5)
backup(); cabo(True)
try:
    sh(f'''echo dev:{PW} | sudo chpasswd; pkill -x swayidle; killapps; w31ctl desktop 1; app t1 foot; waitwin 1; printf 'lock = 2\\nscreen-off = 4\\n' > ~/.config/w31/power.ini; printf '[saver]\\nname = lines\\ndelay = 1\\n' > ~/.config/w31/saver.ini
for k in "$(wlr-randr --json | python3 -c 'import json,sys; o=json.load(sys.stdin)[0]; print(*[o[k] or "" for k in ("make","model","serial")])' | sed 's/ *$//')" Virtual-1; do [ -n "$k" ] && printf "[$k]\\non = 1\\nmode = 1600x1000\\npos = 0,0\\nscale = 1\\ntransform = normal\\n"; done > ~/.config/w31/displays.ini''')
    check('acesa', acesa(), sinal()); move(700, 500); sh('(W31_MINUTE=1 setsid w31-idle >/dev/null 2>&1 &); sleep .3'); move(710, 510) # "minutos" de 1 s: protetor em 1, tranca em 2, apaga em 4
    check('apaga no prazo', until(escura, 9), sinal()); time.sleep(1)
    check('o monitor se desconecta e volta', cai()); check('e continua apagado', fica(4), sinal()); check('conectado, sem receber sinal', sinal()[0] == 'connected' and escura(), sinal())
    cai(); check('de novo, e continua', fica(2), sinal()); v = {p: cpu(p) for p in ('w31-wm', 'river', 'w31-saver')}; check('sem gastar processador enquanto isso', all(x <= 10 for x in v.values()), v)
    # caiu uma segunda vez no escuro: um aviso ia para o monitor que ja nao existia, e isso derrubava o river e a sessao inteira
    r = river(); sh('notify-send -u critical "chegou no escuro"'); time.sleep(.8); check('um aviso no escuro nao derruba a sessao', river() == r and escura(), (r, river(), sinal()))
    v = camada(); check('nem a janela de camada de outro programa', v == 'configure' and river() == r and escura(), (v, r, river())); c = clarao(lambda: (cai(), cai())); check('e nem por um instante ela acende', c[0] == 0 and c[1] > 60, c); v = camada(); check('por mais que ele caia', v == 'configure' and river() == r and fica(1), (v, r, river()))
    sh('app t2 w31-mines; sleep .5'); check('um programa que abre nao a acende', escura(), sinal())
    # (o foot nao serve aqui: sem monitor nenhum ele desiste de abrir)
    move(300, 300); check('o mouse a acende', until(acesa, 3), sinal()); check('na resolucao de antes', until(lambda: modo() == '1600x1000', 6), modo()); check('ainda trancada', trancada()); sh('pkill -x swayidle')
    check('a senha abre', abre()); s = wait(lambda s: len(s.wins) == 2 and all(w.w for w in s.wins)); check('com o programa que abriu no escuro', len(s.wins) == 2, s); check('sem o protetor', not sh('pgrep -x w31-saver').strip()); shot('off1')
    check('o aviso que chegou no escuro esta a vista', until(lambda: aviso() > 2000, 3), aviso()); click(1450, 60); check('e fecha com um clique', until(lambda: aviso() == 0, 3), aviso())
    # ninguem para avisar que a pessoa voltou (o swayidle caiu): uma tecla acende assim mesmo
    sh('w31-idle --off'); time.sleep(.5); cai(); check('sem o swayidle: continua apagada', fica(1.5), sinal()); key('shift'); check('e uma tecla acende', until(acesa, 3), sinal())
    sh('w31-idle --off'); time.sleep(.5); cai(); a = escura(); sh('w31-lock --wake'); check('w31-lock --wake (tampa, botao de ligar) acende', a and until(acesa, 2), (a, sinal()))
    # trancar com a tela assim nao pode esperar por ela: e' o que se faz antes de suspender
    sh('w31-idle --off'); time.sleep(.5); cai(); t = time.time(); r = sh('timeout 5 w31-lock >/dev/null 2>&1; echo $?').strip(); check('trancar no escuro nao espera pela tela', r == '0' and trancada() and time.time() - t < 3 and escura(), (r, time.time() - t, sinal())); move(500, 500); check('acende trancada', until(acesa, 3) and trancada(), sinal()); check('e a senha abre', abre())
    # acordou durante a queda: o monitor volta aceso
    sh('w31-idle --off; sleep .4; w31-idle --on'); cai(); check('acordou antes de o monitor voltar: ele volta aceso', until(acesa, 3), sinal())
    # o window manager caiu no escuro: melhor uma tela acesa do que uma preta para sempre
    sh('w31-idle --off'); time.sleep(.5); cai(); a = escura(); sh('pkill -KILL -x w31-wm'); check('o window manager caiu no escuro: a tela acende, e ele volta', a and until(acesa, 5) and until(lambda: sh('w31ctl list 2>/dev/null | grep -cE "foot|mines"').strip() == '2', 6), (a, sinal()))
finally:
    cabo(False); sh('pkill -x swayidle; w31-lock --wake; pkill -x swaylock; w31-saver --stop; rm -f $XDG_RUNTIME_DIR/w31-dark; killapps; rm -f ~/.config/w31/displays.ini; wlr-randr --output Virtual-1 --on --mode 1600x1000; sleep .6'); restore()
finish()
