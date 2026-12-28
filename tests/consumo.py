# Quanto cada parte gasta em cada situacao: tests/consumo.py [parte do nome]. Na VM, com a versao otimizada (W31_BUILD=build-rel bash ~/w31/tests/guest-session.sh).
# ms/s de CPU (10 ms/s = 1% de um nucleo) / vezes por segundo que acordou. "quadros": quantas vezes por segundo a tela foi refeita.
# O river aqui desenha sem GPU (NOGL=1): num computador de verdade ele gasta bem menos CPU; o que importa dele sao os quadros.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
import threading
ctl_ = ctl # lib.ctl: abre um assunto do Painel
NOSSOS = ['river', 'w31-wm', 'w31-bar', 'w31-progman', 'w31-fileman', 'w31-control', 'w31-mines', 'w31-saver', 'w31-session', 'swayidle', 'swaylock', 'Xwayland', 'polkit-mate-aut', 'foot', 'xdg-desktop-por']
def mede(s, fazer=None):
    r = {}; t = threading.Thread(target=lambda: r.update(json.loads(sh(f'sudo python3 ~/w31/tests/gasto.py {s}')))); t.start(); time.sleep(.6); e = time.time() + s - .8
    while fazer and time.time() < e: fazer()
    t.join(); return r
def linha(nome, r):
    g = r['gasto']; o = [f'{c} {g[c][0]:.2f}/{g[c][1]:.1f}' for c in NOSSOS if c in g and (g[c][0] >= .01 or g[c][1] >= .05)]
    print(f"{nome:44} quadros {r['quadros']:6.1f}  " + '  '.join(o), flush=True); return r
def tela(on): sh('w31-idle --on' if on else 'w31-idle --off'); time.sleep(1.5)
def ctl(c, i): sh(f'w31ctl win-{c} {i}')
if __name__ == '__main__':
    so = sys.argv[1] if len(sys.argv) > 1 else ''; S = 7
    backup(); sh('''killapps; w31ctl desktop 1; mkdir -p ~/bateria/BAT0 ~/bateria/AC; cd ~/bateria/BAT0; for x in type=Battery present=1 capacity=71 status=Discharging energy_now=35000000 energy_full=50000000 energy_full_design=55000000 power_now=9000000; do echo ${x#*=} > ${x%=*}; done; echo Mains > ../AC/type; echo 0 > ../AC/online; pkill -x w31-bar'''); time.sleep(4)
    P = next(w for w in st().all if w.app == 'w31-progman').id
    def cena(nome, prepara=None, fazer=None, desfaz=None, s=S):
        if so and so not in nome: return
        if prepara: prepara()
        time.sleep(1.5); linha(nome, mede(s, fazer))
        if desfaz: desfaz()
        time.sleep(.5)
    def abre(*a): sh('\n'.join(f'app m{i} {c}' for i, c in enumerate(a)) + f'\nwaitwin {len(a)}'); time.sleep(1.5)
    fecha = lambda: sh('killapps')
    foco = lambda n=0: ctl('focus', st().wins[n].id)
    move(1500, 900); cena('parado, so o Gerenciador de Programas', s=30)
    cena('parado, 3 programas abertos', lambda: abre('foot', 'foot', 'w31-fileman'))
    cena('mouse passeando pela tela', None, lambda: [move(300 + i * 20, 300 + i * 10) for i in range(40)])
    cena('mouse passeando pela barra', None, lambda: [move(1340 + i * 6, 10) for i in range(40)])
    cena('digitando num terminal', lambda: ctl('focus', next(w.id for w in st().wins if w.app == 'foot')), lambda: typ('abc '))
    cena('arrastando uma janela', None, lambda: (lambda w: drag(w.x + 200, w.y - 10, w.x + 260, w.y + 40) or drag(w.x + 260, w.y + 40, w.x + 200, w.y - 10))(st().focus))
    cena('trocando de desktop', None, lambda: (key('meta_l-pgdn'), time.sleep(.3), key('meta_l-pgup'), time.sleep(.3)))
    cena('minimizando e restaurando', None, lambda: (key('meta_l-d'), time.sleep(.4), key('meta_l-d'), time.sleep(.4)))
    cena('tela de desktops aberta, tudo parado', lambda: key('meta_l'), None, lambda: key('esc')); fecha()
    cena('um aviso na tela', lambda: sh('notify-send -u critical "fica ate alguem ver"; sleep 5')); sh('pkill -x w31-bar; sleep 5')
    cena('musica tocando', lambda: sh('python3 -c "import wave,random; w=wave.open(\'/home/dev/m.wav\',\'wb\'); w.setparams((2,2,48000,0,\'NONE\',\'\')); w.writeframes(random.randbytes(48000*4*20))"; app mus pw-play --volume 0.1 /home/dev/m.wav; sleep 2'), None, lambda: sh('systemctl --user stop app-mus; rm -f ~/m.wav'))
    pad(); cena('dedo andando no touchpad', None, lambda: pad('swipe 1 600 0 1500')); cena('trocando de desktop com tres dedos', lambda: sh('app a foot; waitwin 1'), lambda: (pad('swipe 3 -60 0'), pad('swipe 3 60 0')), lambda: sh('killapps; w31ctl desktop 1'))
    corre = "foot sh -c 'while :; do date +%N; sleep .02; done'"
    cena('um terminal rolando sem parar', lambda: abre(corre)); cena('o mesmo, atras de outra maximizada', lambda: (sh('app z foot; waitwin 2'), time.sleep(.5), key('meta_l-up')))
    cena('o mesmo, noutro desktop', lambda: key('meta_l-2')); cena('o mesmo, minimizado', lambda: (key('meta_l-1'), sh('w31ctl show-desktop'))); cena('o mesmo, na tela de desktops', lambda: (sh('w31ctl show-desktop'), key('meta_l')), None, lambda: key('esc')); fecha()
    cena('Campo Minado jogando', lambda: (abre('w31-mines'), click(st().wins[0].x + 60, st().wins[0].y + 120))); fecha()
    for t in ('network', 'bluetooth', 'sound', 'power', 'display', 'desktop', 'datetime', 'printers', 'system'): cena(f'Painel: {t}', lambda: globals()['ctl_'](t), None, lambda: sh('systemctl --user stop app-ctl'), 6)
    for n in ('stars', 'marquee', 'lines', 'blank'): cena(f'protetor de tela: {n}', lambda: sh(f"printf '[saver]\\nname = {n}\\n' > ~/.config/w31/saver.ini; app s w31-saver; sleep 1"), None, lambda: sh('w31-saver --stop; systemctl --user stop app-s'), 6)
    sh('echo 1 > ~/bateria/AC/online; echo Charging > ~/bateria/BAT0/status')
    for n in ('stars', 'marquee', 'lines'): cena(f'protetor de tela na tomada: {n}', lambda: sh(f"printf '[saver]\\nname = {n}\\n' > ~/.config/w31/saver.ini; app s w31-saver; sleep 1"), None, lambda: sh('w31-saver --stop; systemctl --user stop app-s'), 6)
    cena('tela apagada', lambda: tela(False), None, lambda: tela(True), 20)
    cena('tela apagada, terminal rolando', lambda: (abre(corre), tela(False)), None, lambda: tela(True)); fecha()
    sh('rm -rf ~/bateria/*'); restore()
