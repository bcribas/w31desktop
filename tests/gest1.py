# Gestos no touchpad (um de mentira, multitoque): trocar de desktop, a tela de desktops, e quando nao fazer nada.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
backup(); sh('killapps; rm -f ~/.config/w31/wm.ini; w31ctl reload'); pad()
acl = sh('for e in /dev/input/event*; do getfacl -p $e 2>/dev/null | grep -q "^user:dev:rw" && udevadm info -q property $e | grep -E "ID_INPUT_(TOUCHPAD|KEYBOARD|MOUSE)=1"; done')
check('a regra udev da acesso ao touchpad', 'ID_INPUT_TOUCHPAD=1' in acl, acl); check('e a mais nada (teclado, mouse)', 'KEYBOARD' not in acl and 'MOUSE' not in acl, acl)
for i in (1, 2, 3): sh(f'w31ctl desktop {i}; app p{i} foot -T pad{i}'); wait(lambda s: named(f'pad{i}', s) and named(f'pad{i}', s).w, 6)
sh('w31ctl desktop 2'); time.sleep(.6)
def cur(want): return wait(lambda s: s.cur == want, 2).cur
for m, ms in (('normal', 'animada'), ('off', 'sem animacao')):
    ini('animation', m); sh('w31ctl desktop 2'); time.sleep(.5)
    pad('swipe 3 40 0'); check(f'tres dedos para a direita: desktop da esquerda ({ms})', cur(1) == 1, st())
    pad('swipe 3 40 0'); check(f'no primeiro desktop nao passa dali ({ms})', cur(1) == 1, st())
    pad('swipe 3 -40 0'); check(f'tres dedos para a esquerda: desktop da direita ({ms})', cur(2) == 2, st())
    pad('swipe 4 -40 0'); check(f'quatro dedos tambem ({ms})', cur(3) == 3, st())
    pad('swipe 4 40 0'); cur(2)
    pad('swipe 3 6 0 500 200'); check(f'um movimento curto e lento nao troca ({ms})', st().cur == 2, st())
    pad('swipe 3 14 0 90 10'); check(f'um curto e rapido troca ({ms})', cur(1) == 1, st())
    pad('swipe 3 -40 0'); cur(2)
    pad('swipe 2 -40 0'); check(f'dois dedos continuam sendo rolagem ({ms})', st().cur == 2, st())
    def over(): # a tela de desktops esta aberta?
        im = grab(); return count(im, (128, 128, 128)) > W * H * .15
    pad('swipe 3 0 -25'); time.sleep(.5); check(f'tres dedos para cima: tela de desktops ({ms})', over())
    pad('swipe 3 0 -25'); time.sleep(.4); check(f'para cima de novo: continua aberta ({ms})', over())
    pad('swipe 3 -14 0 600'); key('ret'); time.sleep(.6); check(f'nela, para o lado escolhe o proximo ({ms})', cur(3) == 3 and not over(), st())
    pad('swipe 3 0 -25'); time.sleep(.4); pad('swipe 3 0 25'); time.sleep(.6); check(f'para baixo: fecha ({ms})', not over() and st().cur == 3)
# ---- a janela acompanha os dedos
ini('animation', 'normal'); sh('w31ctl desktop 2'); time.sleep(.6)
sh(f"w31ctl win-minimize $(idof w31-progman); w31ctl win-at {named('pad2').id} 400 300 600 400"); time.sleep(.5)
def left(): # onde comeca a janela na tela
    im = grab(); y = 292; return next((x for x in range(0, W) if im.getpixel((x, y)) == (0, 0, 128)), None)
a = left(); pad('swipe 3 18 0 300 1500', wait=False); time.sleep(1.1); b = left(); time.sleep(1.5); c = left()
check('com os dedos parados no meio, a janela fica no meio do caminho', a and b and a + 200 < b < a + 1400, (a, b, c)); check('e ao soltar completa a troca', cur(1) == 1, st())
sh('w31ctl desktop 2'); time.sleep(.6); pad('swipe 3 9 0 300 1500', wait=False); time.sleep(1.1); b = left(); time.sleep(1.6)
check('se andou pouco, volta para onde estava', b and b > a + 50 and left() == a and st().cur == 2, (a, b, left()))
# ---- desligado, ou com a tela bloqueada
sh("sed -i '/^\\[input\\]/a touchpad-gestures = 0' ~/.config/w31/wm.ini; w31ctl reload"); time.sleep(.4)
pad('swipe 3 40 0'); check('desligado no Painel: nada acontece', st().cur == 2, st())
sh("sed -i 's/^touchpad-gestures = 0/touchpad-gestures = 1/' ~/.config/w31/wm.ini; w31ctl reload"); time.sleep(.4)
sh("sed -i '/^\\[input\\]/a touchpad-off = 1' ~/.config/w31/wm.ini; w31ctl reload"); time.sleep(.4); pad('swipe 3 40 0'); check('touchpad desligado no Painel: sem gestos', st().cur == 2, st()); sh("sed -i '/^touchpad-off/d' ~/.config/w31/wm.ini; w31ctl reload"); time.sleep(.4)
sh('w31ctl desktop 2; setsid -f swaylock -c 000000 >/dev/null 2>&1; sleep 1.5'); pad('swipe 3 40 0'); pad('swipe 3 0 -25'); sh('pkill -USR1 -x swaylock; sleep .8'); check('com a tela bloqueada: nada', st().cur == 2 and not over(), st())
# ---- touchpad ligado depois
sh('sudo pkill -f "^python3 .*touchpad.py$"; sleep 1'); pad(); time.sleep(1); pad('swipe 3 40 0'); check('touchpad ligado com a sessao aberta tambem vale', cur(1) == 1, st())
# ---- a opcao no Painel, nas duas linguas (o proprio dialogo confere se os textos cabem)
for lang, o, k in (('en_US.UTF-8', 'u', 'w'), ('pt_BR.UTF-8', 'p', 'c')):
    sh(f'systemctl --user stop app-ctl; app ctl env LANG={lang} w31-control mouse'); s = wait(lambda s: s['w31-control'] and s['w31-control'].w, 5); time.sleep(.6); a = len(st().all); key('alt-' + o); s = wait(lambda s: len(s.all) > a, 4); time.sleep(.4)
    shot('touchpad-' + lang[:2]); check(f'{lang[:2]}: abre o dialogo do Touchpad', len(s.all) > a, s); key('alt-' + k, 'ret'); time.sleep(.6); v = re.findall(r'^touchpad-gestures *= *(\d)', cfg('wm.ini'), re.M); check(f'{lang[:2]}: a caixa liga e desliga os gestos', v == [{'w': '0', 'c': '1'}[k]], cfg('wm.ini')); key('esc'); time.sleep(.3)
sh('systemctl --user stop app-ctl; pkill -x foot; sudo pkill -f "^python3 .*touchpad.py$"')
restore(); finish()
