# A sessao inteira em portugues: abre os dialogos todos; cada um confere sozinho se os textos cabem (W31_FITS, ver dialog.c), e finish() cobra.
# As outras suites rodam em ingles e cobram o mesmo, entao as duas linguas ficam cobertas. Fotos em tests/out/pt-*.png.
from lib import *
def session(lang): sh((f'echo {lang} > ~/w31-lingua' if lang else 'rm -f ~/w31-lingua') + '; bash ~/w31/tests/guest-session.sh >/dev/null 2>&1')
backup(); sh('rm -f ~/.config/w31/{progman,icons,env}*'); session('pt_BR.UTF-8')
G = 'Gerenciador de Programas'
check('a sessao fala portugues', until(lambda: named(G), 8), st()); names = set()
def dlg(name, *keys, close=1): # abre com essas teclas, fotografa, fecha
    time.sleep(.25); a = len(st().all); key(*keys); s = wait(lambda s: len(s.all) > a, 3); time.sleep(.5); ok = len(s.all) > a; check('abre: ' + name, ok, (keys, s)); shot('pt-' + name); names.add(s.focus.title if s.focus else '')
    for _ in range(close if ok else 0): key('esc'); wait(lambda s: len(s.all) <= a, 2)
def menus(first, n, name): # abre os menus um a um: cada um confere se ha letra repetida
    key(first); time.sleep(.3); shot(name)
    for _ in range(n - 1): key('right'); time.sleep(.2)
    key('esc', 'esc'); time.sleep(.2)
# Painel de Controle
PANEL = {'color': ['alt-s', 'alt-d'], 'fonts': [], 'desktop': ['alt-e'], 'mouse': ['alt-c'], 'keyboard': ['alt-a'], 'shortcuts': ['alt-n', 'alt-m', 'alt-t'], 'printers': ['alt-n'], 'network': [], 'bluetooth': [], 'sounds': ['alt-p', 'alt-3'], 'sound': [], 'icons': ['alt-m', 'alt-3'],
         'display': ['alt-n'], 'power': [], 'datetime': [], 'international': [], 'programs': [], 'notifications': [], 'system': [], 'gnome': []}
apps = re.findall(r'^\t\{ "([a-z]+)", "[^"]*", "([^"]*)"', open(ROOT + '/src/control/main.c').read(), re.M); check('todos os assuntos do Painel estao aqui', {a for a, _ in apps} == set(PANEL), {a for a, _ in apps} ^ set(PANEL))
w = ctl(); shot('pt-painel'); check('Painel de Controle', w and w.title == 'Painel de Controle', w)
for a, sub in PANEL.items():
    w = ctl(a); time.sleep(.3); check('abre: ' + a, w, st()); shot('pt-' + a)
    for k in sub:
        if (a, k) == ('color', 'alt-d'): key(k); time.sleep(.4); shot('pt-color-mais') # a propria janela cresce
        else: dlg(f'{a}-{k[4:]}', k)
ctl('icons'); key('alt-3'); time.sleep(.6); dlg('pasta-do-31', 'alt-p')
sh("printf '[saver]\\nname = marquee\\n' > ~/.config/w31/saver.ini"); ctl('desktop'); dlg('letreiro', 'alt-o')
sh('systemctl --user stop app-ctl; rm -f ~/.config/w31/saver.ini; app ctl w31-control pointer'); time.sleep(1.2); shot('pt-ponteiro'); sh('systemctl --user stop app-ctl; w31ctl win-focus $(idof w31-progman)'); time.sleep(.5)
# Gerenciador de Programas
for n, k in (('sobre', ('alt-u', 's')), ('novo', ('alt-a', 'n')), ('mover', ('f7',)), ('copiar', ('f8',)), ('propriedades', ('alt-ret',)), ('excluir', ('delete',)), ('executar', ('alt-a', 'x'))): dlg(n, *k)
key('alt-a', 's'); time.sleep(.8); shot('pt-encerrar'); check('encerrar pergunta', count(grab(), (255, 255, 0), (600, 400, 1000, 600)) > 300); key('esc'); time.sleep(.4)
menus('alt-a', 4, 'pt-menu-programas')
# Campo Minado
sh('app m w31-mines'); wait(lambda s: s['w31-mines'], 5); time.sleep(.5); shot('pt-minas')
for n, k in (('minas-pers', ('alt-j', 'p')), ('minas-tempos', ('alt-j', 'l')), ('minas-ajuda', ('f1',))): dlg(n, *k)
sh('systemctl --user stop app-m')
plain = ctl('power').h; sh('systemctl --user stop app-ctl') # sem bateria
# botao de ligar, com bateria (o texto dela tambem tem de caber)
sh('mkdir -p ~/bateria/BAT0; cd ~/bateria/BAT0; echo Battery > type; echo 9 > capacity; echo Discharging > status; echo 4500000 > energy_now; echo 50000000 > energy_full; echo 62500000 > energy_full_design; echo 10000000 > power_now'); time.sleep(1.5)
qmp.q('system_powerdown'); check('abre: desligar', until(lambda: named('Desligar'), 4), st()); time.sleep(.5); shot('pt-desligar'); key('esc'); w = ctl('power'); time.sleep(.4); shot('pt-energia-bateria'); check('Energia mostra a bateria', w and w.h > plain, (w, plain)); sh('systemctl --user stop app-ctl; rm -rf ~/bateria/*')
# Gerenciador de Arquivos
sh('mkdir -p ~/lab2/pasta; echo oi > ~/lab2/nota.txt; app fm w31-fileman ~/lab2'); wait(lambda s: s['w31-fileman'], 5); time.sleep(1); key('end'); time.sleep(.3); shot('pt-arquivos')
for n, k in (('fm-mover', ('f7',)), ('fm-copiar', ('f8',)), ('fm-excluir', ('shift-delete',)), ('fm-propriedades', ('alt-ret',)), ('fm-procurar', ('ctrl-f',)), ('fm-irpara', ('ctrl-l',)), ('fm-abrir-com', ('alt-a', 'c')), ('fm-renomear', ('f2',))): dlg(n, *k)
menus('alt-a', 8, 'pt-menu-arquivos')
sh('killapps; rm -rf ~/lab2'); print('janelas vistas:', sorted(names))
cut = sh('sort -u ~/textos.log 2>/dev/null'); restore(); session(''); sh("cat > ~/textos.log <<'E'\n" + cut + 'E\n[ -s ~/textos.log ] || rm -f ~/textos.log'); finish()
