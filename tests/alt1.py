# Alt+Tab e Alt+Esc: so entre as janelas abertas, e uma borda em volta da que vai receber o foco
from lib import *
AZ = (0, 0, 128)
def borda(w, im=None): # quantos lados da moldura desta janela estao com a borda azul
    im = im or grab(); x, y, W_, H_ = w.x - B, w.y - T - B, w.w + 2 * B, w.h + T + 2 * B
    return sum(im.getpixel(p) == AZ for p in ((x + W_ // 3, y + 3), (x + W_ // 3, y + H_ - 4), (x + 3, y + H_ // 2), (x + W_ - 4, y + H_ // 2)))
caixa = lambda im: im.getpixel((800 - 185, 500 - 24)) != (0, 128, 128)
def lados(): im = grab(); s = {w.title: borda(w, im) for w in st().wins if 'm' not in w.fl}; return [t for t, n in s.items() if n == 4]
backup(); sh('''printf 'zoom = 1\\nanimation = off\\n' > ~/.config/w31/wm.ini; w31ctl reload; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman)
for i in 1 2 3; do app t$i foot -T j$i; waitwin $i; done; sleep .4; for i in 1 2 3; do w31ctl win-at $(idt foot j$i | head -1) 1 1 1 1; done''')
J = lambda n: next(w for w in st().wins if w.title == n)
def lugar(): 
    for n, (x, y) in {'j1': (60, 80), 'j2': (560, 80), 'j3': (1060, 80)}.items(): sh(f'w31ctl win-at {J(n).id} {x} {y} 440 300')
    sh(''.join(f'w31ctl win-focus {J(n).id}; ' for n in ('j1', 'j2', 'j3')) + 'sleep .4')
try:
    lugar(); w = J('j1'); im = grab(); B = next(i for i in range(12) if im.getpixel((w.x - 1 - i, w.y + 200)) == (0, 128, 128)); T = next(i for i in range(60) if im.getpixel((w.x + 100, w.y - 1 - i)) == (0, 128, 128)) - B; print('moldura', B, T)
    qmp.key('alt', True); key('tab'); time.sleep(.3); a = lados(); shot('alt-tab'); key('tab'); time.sleep(.3); b = lados(); key('tab'); time.sleep(.3); c = lados(); check('a borda anda junto com o Alt+Tab', (a, b, c) == (['j2'], ['j1'], ['j3']), (a, b, c)); check('o foco so muda ao soltar', st().focus.title == 'j3', st()); key('tab'); qmp.key('alt', False); time.sleep(.4)
    check('soltou: o foco vai para ela', st().focus.title == 'j2', st()); check('e a borda some', not lados(), lados())
    lugar(); qmp.key('alt', True); key('tab', 'esc'); time.sleep(.2); qmp.key('alt', False); time.sleep(.3); check('Esc desiste, sem deixar borda', st().focus.title == 'j3' and not lados(), (st(), lados()))
    # as minimizadas ficam de fora
    lugar(); sh(f'w31ctl win-minimize {J("j2").id}; sleep .4'); v = []; qmp.key('alt', True)
    for _ in range(4): key('tab'); time.sleep(.2); v += lados()
    qmp.key('alt', False); time.sleep(.4); check('Alt+Tab pula a minimizada', v == ['j1', 'j3', 'j1', 'j3'] and 'm' in J('j2').fl, (v, st())); v = []
    for _ in range(4): key('alt-esc'); time.sleep(.25); v.append(st().focus.title)
    check('Alt+Esc tambem', v == ['j1', 'j3', 'j1', 'j3'] and 'm' in J('j2').fl, (v, st())); qmp.key('alt', True); key('shift-tab'); time.sleep(.2); a = lados(); qmp.key('alt', False); check('e para tras', a == ['j1'], a)
    # atras de outra: a borda aparece por cima
    lugar(); sh(f'w31ctl win-at {J("j3").id} 500 60 700 500; sleep .4'); qmp.key('alt', True); key('tab'); time.sleep(.3); a = borda(J('j2')); shot('alt-tab-atras'); qmp.key('alt', False); time.sleep(.3); check('uma janela tapada mostra a borda por cima', a == 4, a)
    # todas minimizadas: nao ha para onde ir
    sh('w31ctl show-desktop; sleep .5'); qmp.key('alt', True); key('tab'); time.sleep(.3); im = grab(); qmp.key('alt', False); time.sleep(.3); s = st(); check('todas minimizadas: nada acontece', not caixa(im) and all('m' in w.fl for w in s.wins), s); sh('w31ctl show-desktop; sleep .4')
    # em todos os desktops (Super+Tab): sem borda para uma janela que nao esta a vista
    lugar(); sh(f'w31ctl win-send {J("j1").id} 2; w31ctl win-minimize {J("j2").id}; sleep .5'); qmp.key('meta_l', True); key('tab'); time.sleep(.3); im = grab(); a = lados(); qmp.key('meta_l', False); time.sleep(.5); s = st(); check('Super+Tab leva ao outro desktop, sem borda solta aqui', caixa(im) and not a and s.focus.title == 'j1' and s.cur == 2, (a, s))
finally: qmp.key('alt', False); qmp.key('meta_l', False); sh('killapps; w31ctl desktop 1'); restore()
finish()
