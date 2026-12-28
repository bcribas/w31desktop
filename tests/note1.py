# A lista de avisos (o envelope) se limpa sozinha: aviso resolvido, retirado pelo programa, visto na janela dele, ou velho
# limite: 200 segundos
from lib import *
def lst(): return re.findall(r'"([^"]*)"', sh('busctl --user call org.freedesktop.Notifications /org/freedesktop/Notifications org.w31.Notifications List').split(' ', 2)[-1])
def note(t, *op): sh(f'notify-send {" ".join(op)} "{t}"'); time.sleep(.1)
def conf(**k): sh('mkdir -p ~/.config/w31; printf "[notify]\\n' + ''.join(f'{a} = {b}\\n' for a, b in k.items()) + '" > ~/.config/w31/bar.ini'); time.sleep(.6)
def close(i): sh(f'busctl --user call org.freedesktop.Notifications /org/freedesktop/Notifications org.freedesktop.Notifications CloseNotification u {i}')
def mail(): b = bar(); return b[0] + 164, b[1] + 10 # o envelope
def ali(t): # a pessoa mexendo no mouse por t segundos
    e = time.time() + t
    while time.time() < e: move(400, 500); time.sleep(.3); move(420, 520); time.sleep(.3)
def restart(): sh('pkill -x w31-bar; sleep .5'); until(bar, 10); until(lambda: 'List' in sh('busctl --user introspect org.freedesktop.Notifications /org/freedesktop/Notifications org.w31.Notifications'), 8); time.sleep(.5)
backup(); sh('killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); rm -f ~/.config/w31/bar.ini'); move(400, 500); restart(); b0 = bar()
try:
    # de fabrica: uma hora. Nada some cedo demais
    note('um'); note('dois'); time.sleep(.5); check('entram na lista, o mais novo primeiro', lst() == ['dois', 'um'], lst()); check('a barra mostra quantos', bar()[2] == b0[2] + 12, (b0, bar()))
    time.sleep(8); check('sairam da tela, mas continuam na lista', lst() == ['dois', 'um'] and count(grab(), (0, 0, 128), (1200, 21, 1600, 300)) == 0, lst())
    click(*mail()); time.sleep(.4); shot('avisos-lista'); im = grab(); check('o envelope mostra a lista', count(im, (255, 255, 255), (1200, 21, 1600, 300)) > 5000); key('esc'); time.sleep(.4); check('vistos: a barra para de contar', bar()[2] == b0[2] and lst() == ['dois', 'um'], bar())
    click(*mail()); time.sleep(.4); key('down', 'ret'); time.sleep(.5); check('escolher um na lista resolve so ele', lst() == ['um'] or lst() == ['dois'], lst())
    click(*mail()); time.sleep(.4); key('c'); time.sleep(.5); check('Limpar Tudo', lst() == [], lst())
    # quem resolve o aviso na tela
    note('clicado'); time.sleep(.3); click(1450, 60); time.sleep(.5); check('clicar no aviso tira da lista', lst() == [], lst())
    i = sh('notify-send -p retirado').strip(); time.sleep(.3); a = lst(); close(i); time.sleep(.3); check('o programa retirou: sai tambem da lista', a == ['retirado'] and lst() == [], (a, lst()))
    i = sh('notify-send -p -t 2000 "retirado depois"').strip(); time.sleep(3); a = lst(); close(i); time.sleep(.3); check('mesmo depois de ter saido da tela', a == ['retirado depois'] and lst() == [], (a, lst()))
    note('de passagem', '-e'); check('aviso de passagem nem entra', lst() == [], lst())
    # quem troca um aviso por outro nao enche a lista
    sh(r'''cat > ~/troca.py <<'FIM'
import dbus, time
o = dbus.Interface(dbus.SessionBus().get_object('org.freedesktop.Notifications', '/org/freedesktop/Notifications'), 'org.freedesktop.Notifications'); i = 0
for k in range(5): i = o.Notify('copia', i, '', f'{k * 20}%', '', [], {}, 2000); time.sleep(.2 if k < 3 else 2.6)
FIM
python3 ~/troca.py; rm -f ~/troca.py'''); time.sleep(.3); check('progresso: um so, com o ultimo texto', lst() == ['80%'], lst())
    # a pessoa foi ver no proprio programa
    sh('app a foot; app b emacs; waitwin 2; w31ctl win-focus $(idof emacs)'); time.sleep(.5); note('do terminal', '-t 2000', '-h string:desktop-entry:foot'); note('outro'); time.sleep(2.6); a = lst(); sh('w31ctl win-focus $(idof foot)'); time.sleep(.6); check('ir para a janela do programa tira os avisos dele, e so os dele', a == ['outro', 'do terminal', '80%'] and lst() == ['outro', '80%'], (a, lst()))
    note('com ele na frente', '-t 2000', '-h string:desktop-entry:foot'); time.sleep(.3); a = lst(); time.sleep(2.6); check('e o que chega com ele na frente some junto com o aviso', a[0] == 'com ele na frente' and lst() == ['outro', '80%'], (a, lst())); sh('killapps')
    for k in range(20): sh(f'notify-send -t 200 "n{k}"')
    time.sleep(.6); check('nunca mais de 15', len(lst()) == 15 and lst()[0] == 'n19', lst())
    # o tempo na lista
    conf(keep='0.1'); note('curto', '-t 2000'); ali(3.2); a = lst(); check('dentro do prazo, fica', 'curto' in a, a); check('passado o prazo (6 s aqui), some sozinho', until(lambda: ali(.6) or lst() == [], 8), lst()); check('e a barra volta ao tamanho de antes', until(lambda: bar()[2] == b0[2], 2), bar())
    note('urgente', '-u critical'); ali(8); check('urgente, na tela ate alguem ver: a lista espera', lst() == ['urgente'], lst()); click(1450, 60); time.sleep(.4); check('visto, sai', lst() == [], lst())
    # longe do computador (aqui, 3 s sem mexer em nada) o prazo para; ao voltar, conta de novo
    note('enquanto fora', '-t 2000'); time.sleep(9); a = lst(); check('longe do computador, nada some', a == ['enquanto fora'], a); move(420, 520); time.sleep(.5); move(400, 500); time.sleep(.6); check('ao voltar ainda esta la', lst() == ['enquanto fora'], lst())
    check('e some depois do prazo com a pessoa ali', until(lambda: ali(.6) or lst() == [], 9), lst())
    conf(keep=0); note('para sempre', '-t 300'); time.sleep(7.5); check('ate eu limpar: nao some', lst() == ['para sempre'], lst()); conf(keep='x'); check('valor estragado nao apaga nada na hora', lst() in (['para sempre'], []), lst())
    # Painel
    sh('rm -f ~/.config/w31/bar.ini'); w = ctl('notifications'); shot('avisos-painel'); key('alt-e'); time.sleep(.2); key('home', 'ret'); time.sleep(.2); key('ret') if st()['w31-control'] else None; time.sleep(.6); c = cfg('bar.ini'); check('o Painel grava quanto tempo guardar', re.search(r'keep ?= ?10\b', c), c)
finally: sh('killapps; rm -f ~/troca.py'); restore(); restart()
finish()
