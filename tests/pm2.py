# Sobre o Gerenciador de Programas e a surpresa; trocar o icone de um programa pelas Propriedades
from lib import *
backup(); sh('rm -f ~/.config/w31/{progman,icons}.ini; w31ctl desktop 1; killapps; pkill -x w31-progman; sleep 2.5'); p = wait(lambda s: s['w31-progman'] and s['w31-progman'].w)['w31-progman']; sh('w31ctl win-focus ' + p.id); time.sleep(.4)
about = lambda: named('About the Program Manager'); CURT = (0x98, 0, 0)
key('alt-h', 'a'); time.sleep(.6); d = about(); shot('sobre'); check('Sobre abre', d, st())
dbl(d.x + 38, d.y + 40); time.sleep(.5); check('duplo clique comum: nada', about() and count(grab(), CURT) == 0)
h0 = grab().crop((d.x, d.y, d.x + d.w, d.y + d.h)); qmp.key('ctrl', True); qmp.key('shift', True); dbl(d.x + 38, d.y + 40); qmp.key('shift', False); qmp.key('ctrl', False); time.sleep(.5); shot('surpresa1'); check('com Ctrl+Shift, a cortina', count(grab(), CURT) > 2000, count(grab(), CURT))
time.sleep(4.5); shot('surpresa2'); a = grab(); time.sleep(.5); check('os creditos rolam', a.tobytes() != grab().tobytes()); time.sleep(4); shot('surpresa3'); key('ret'); check('OK fecha', until(lambda: not about(), 2))
key('alt-h', 'a'); time.sleep(.6); d2 = about(); check('na proxima vez, o Sobre de sempre', d2 and grab().crop((d2.x, d2.y, d2.x + d2.w, d2.y + d2.h)).getpixel((100, 20)) == h0.getpixel((100, 20)) and count(grab(), CURT) == 0); key('esc'); time.sleep(.3)
key('alt-ret'); time.sleep(.5); shot('props'); key('alt-o'); time.sleep(1.2); shot('props-icone'); d = st().focus; check('Mudar Icone nas Propriedades', d and d.title == 'Change Icon', st())
key('left', 'ret'); time.sleep(.6); key('ret'); time.sleep(.8); m = re.search(r'item = \*[^\t]*\t[^\t]*\t([^\t]+)\t', cfg('progman.ini')); check('o icone escolhido fica gravado', m, cfg('progman.ini')[:600]); shot('props-fim')
restore(); sh('pkill -x w31-progman'); time.sleep(1.5); finish()
