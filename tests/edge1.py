# Arrastar ate a borda da tela: a janela para ali, passa se insistir, e com o ponteiro na borda uma moldura mostra onde ela encaixa
from lib import *
BR, AZ = (255, 255, 255), (0, 0, 128)
def moldura(x, y, w, h, im): # quantos dos 4 lados da borda azul entre dois fios brancos estao la
    az = lambda px, py: im.getpixel((px, py)) == AZ
    return sum([az(x + w // 3, y + 3), az(x + w // 3, y + h - 4), az(x + 3, y + h // 3), az(x + w - 4, y + h // 3)])
def poe(x=500, y=300): sh(f'w31ctl win-at $(idof foot) {x} {y} 600 400; sleep .5'); return st()['foot']
def leva(dx, dy, pego=(300, -10), passos=20, solta=True): # arrasta em passos iguais; devolve a janela antes de soltar
    f = st()['foot']; x, y = f.x + pego[0], f.y + pego[1]; move(x, y); qmp.btn(True); time.sleep(.08)
    for i in range(1, passos + 1): qmp.move(x + dx * i / passos, y + dy * i / passos)
    time.sleep(.3); a = st()['foot']
    if solta: qmp.btn(False); time.sleep(.35)
    return a
backup(); sh("printf 'zoom = 1\\nanimation = off\\n' > ~/.config/w31/wm.ini; w31ctl reload; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); app t1 foot; waitwin 1; sleep .4")
try:
    f = poe(); im = grab(); B = next(i for i in range(12) if im.getpixel((f.x - 1 - i, f.y + 200)) == (0, 128, 128)); print('moldura', B) # quanto a moldura ocupa do lado de fora
    for lado, (dx, dy), eixo, borda in (('esquerda', (-500 + B - 12, 0), 'x', B), ('direita', (1600 - 1100 - B + 12, 0), 'x', 1600 - 600 - B), ('embaixo', (0, 1000 - 700 - B + 12), 'y', 1000 - 400 - B)):
        poe(); a = leva(dx, dy); check(f'{lado}: passando 12 pontos, para na borda', getattr(a, eixo) == borda, (a, borda)); s = 1 if eixo == 'x' and lado == 'direita' or eixo == 'y' else -1
        poe(); a = leva(dx + s * 60 * (eixo == 'x'), dy + 60 * (eixo == 'y')); check(f'{lado}: insistindo, passa', (getattr(a, eixo) - borda) * s == 12 + 60 - 24, (a, borda))
    a = st()['foot']; b = leva(0, -20); check('ja para fora: se move sem salto', b.y == a.y - 20, (a, b))
    # a moldura do encaixe, e o encaixe
    casos = {'esquerda': ((0, 500), (0, 0, 800, 1000)), 'direita': ((1599, 500), (800, 0, 800, 1000)), 'em cima': ((800, 0), (0, 0, 1600, 500)), 'embaixo': ((800, 999), (0, 500, 1600, 500)), 'canto de cima, esquerda': ((0, 40), (0, 0, 800, 500)),
        'canto de cima, direita': ((1560, 0), (800, 0, 800, 500)), 'canto de baixo, esquerda': ((30, 999), (0, 500, 800, 500)), 'canto de baixo, direita': ((1599, 960), (800, 500, 800, 500))}
    for n, ((px, py), (x, y, w, h)) in casos.items():
        f = poe(); a = leva(px - f.x - 300, py - f.y + 10, solta=False); im = grab(); m = moldura(x, y, w, h, im)
        if n in ('esquerda', 'canto de baixo, direita'): shot('encaixe-' + n.split()[0])
        qmp.btn(False); time.sleep(.5); c = st()['foot']; im = grab(); check(f'{n}: a moldura mostra o lugar', m == 4, m); check(f'{n}: e ela encaixa ali', 't' in c.fl and abs(c.x - B - x) < 2 and abs(c.x + c.w + B - x - w) < 10 and abs(c.y + c.h + B - y - h) < 20 and c.y - y < 40, c)
        check(f'{n}: a moldura sai', moldura(x, y, w, h, im) < 3, moldura(x, y, w, h, im)); sh('w31ctl restore; sleep .3'); d = st()['foot']; check(f'{n}: restaurar volta ao que era', (d.x, d.y, d.w, d.h) == (500, 300, 600, 400), d)
    # desistir: volta da borda antes de soltar
    f = poe(); x, y = f.x + 300, f.y - 10; move(x, y); qmp.btn(True)
    for i in range(1, 21): qmp.move(x - x * i / 20, y + 150 * i / 20)
    time.sleep(.3); a = moldura(0, 0, 800, 1000, grab()); qmp.move(300, y + 150); qmp.move(500, y + 150); time.sleep(.3); b = moldura(0, 0, 800, 1000, grab()); qmp.btn(False); time.sleep(.3); f = st()['foot']; check('voltando da borda a moldura some, e nada encaixa', a == 4 and b < 3 and 't' not in f.fl and f.w == 600, (a, b, f))
    # um clique na barra de titulo com o ponteiro na borda da tela nao encaixa nada
    sh('w31ctl win-at $(idof foot) 100 19 600 400; sleep .4'); click(300, 0); check('so clicar na borda nao encaixa', 't' not in st()['foot'].fl, st())
    # encaixada, sair arrastando devolve o tamanho; encaixar de novo guarda o tamanho de verdade
    sh('w31ctl win-at $(idof foot) 500 300 600 400; w31ctl tile left; sleep .4'); leva(300, 200, pego=(200, -8)); f = st()['foot']; check('desencaixa com o tamanho de antes', (f.w, f.h) == (600, 400) and 't' not in f.fl, f)
    # uma janela que nao muda de tamanho resiste, mas nao encaixa
    c = ctl('mouse'); move(c.x + 200, c.y - 10); qmp.btn(True)
    for i in range(1, 21): qmp.move(c.x + 200 - (c.x + 200) * i / 20, 500)
    time.sleep(.3); m = moldura(0, 0, 800, 1000, grab()); qmp.btn(False); time.sleep(.4); d = st()['w31-control']; check('caixa de dialogo nao encaixa', m < 3 and (d.w, d.h) == (c.w, c.h) and 't' not in d.fl, (m, d))
finally: qmp.btn(False); sh('killapps'); restore()
finish()
