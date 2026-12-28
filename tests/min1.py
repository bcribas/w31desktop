# Minimizar e restaurar: a janela encolhe ate virar o icone e volta a partir dele. No fim, tudo igual a sem animacao.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
backup(); sh('killapps; rm -f ~/.config/w31/wm.ini; w31ctl reload; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); app a foot -T um; app b foot -T dois'); wait(lambda s: all(named(n, s) and named(n, s).w for n in ('um', 'dois')), 6)
NAVY, GREEN, MS = (0, 0, 128), (0, 128, 128), 2500
U, D = named('um').id, named('dois').id; P = next(w for w in st().all if w.app == 'w31-progman').id
def by(i, s=None): return next((w for w in (s or st()).all if w.id == i), None)
def pic(): return grab().crop((0, 30, W, H)).tobytes() # sem a barra, por causa do relogio
def end(): time.sleep(MS / 1000 + .5); return pic()
def ctl(c, i): sh(f'w31ctl win-{c} {i}')
def put(): sh(f"w31ctl win-focus {U}; w31ctl win-at {U} 700 200 600 400; w31ctl win-at {D} 60 100 500 300; w31ctl win-focus {D}; w31ctl win-focus {U}"); time.sleep(.6)
def title(im): # a barra de titulo ativa mais comprida, fora a da janela parada 'dois': (x, y, largura)
    im.paste(GREEN, (0, 0, 640, 440)); best = (0, 0, 0)
    for y in range(32, H, 5):
        a = z = None
        for x in range(0, W, 2):
            if im.getpixel((x, y)) != NAVY: continue
            if a is None or x - z > 60: a = x # o texto do titulo abre um buraco
            z = x
            if z - a > best[2] + 6: best = (a, y, z - a)
    return best
def icon(im, w): return len(im.crop((w.x + 4, w.y, w.x + 70, w.y + 60)).getcolors(9999) or []) > 4 # ha algo desenhado na vaga
# ---- sem animacao: na hora, e a referencia do fim
ini('animation', 'off'); put(); aberta = pic(); key('alt-f9'); im = grab(); u = by(U); check('desligada: vira icone de uma vez', 'm' in u.fl and icon(im, u) and im.getpixel((1000, 400)) == GREEN, u); time.sleep(.4); fechada = pic()
ctl('focus', U); time.sleep(.5); check('e volta de uma vez', pic() == aberta)
key('meta_l-up'); time.sleep(.5); cheia = pic(); key('alt-f9'); time.sleep(.5); check('maximizada tambem vira icone', pic() == fechada); ctl('focus', U); time.sleep(.5); check('e volta maximizada', pic() == cheia and 'M' in by(U).fl); key('meta_l-down'); time.sleep(.5)
# ---- lenta de proposito: no meio do caminho
ini('animation', MS); put(); key('alt-f9'); s, im = st(), grab(); u, ic, r0 = by(U, s), icon(im, by(U, s)), im.copy(); t = title(im); check('minimizar: a janela encolhe a caminho do icone', 'm' in u.fl and 80 < t[0] < 710 and 210 < t[1] < 930 and 30 < t[2] < 520, (u, t))
check('o icone so aparece no fim', not ic); check("o foco ja e' da outra", 'f' in by(D, s).fl, s)
y = t[1] + 40; x = t[0] + t[2]; r = next((q for q in range(x, W) if r0.getpixel((q, y)) == GREEN), 0); check('com a moldura inteira, tambem a direita', 30 < r - x < 60 and r0.getpixel((r - 1, y)) == (0, 0, 0) and r0.getpixel((r - 3, y)) == (192, 192, 192), (t, r, [r0.getpixel((r - q, y)) for q in range(1, 6)]))
check('e termina igual ao sem animacao', end() == fechada, by(U))
ctl('focus', U); time.sleep(.1); s, im = st(), grab(); ic = icon(im, u); t = title(im); check('restaurar: cresce a partir do icone, ja com o foco', 'f' in by(U, s).fl and 'm' not in by(U, s).fl and 20 < t[0] < 700 and t[1] > 210 and 20 < t[2] < 520, (s, t)); check('no fim, igual', end() == aberta)
sh('rm -f ~/tecla'); key('alt-f9'); time.sleep(MS / 1000); ini('animation', 5000); ctl('focus', U); typ('touch tecla'); key('ret'); check('o teclado ja escreve nela enquanto ela cresce', until(lambda: 'tecla' in sh('ls ~'), 1.5)); im = grab(); check('ainda no caminho', im.crop((0, 30, W, H)).tobytes() != aberta); typ('clear'); key('ret'); time.sleep(4); sh('rm -f ~/tecla'); ini('animation', 'off'); ini('animation', MS); put(); time.sleep(.5); aberta = pic(); check('e chegou', grab().getpixel((1000, 580)) != GREEN)
key('alt-f9'); time.sleep(.2); ctl('focus', U); check('mudar de ideia no meio: volta', end() == aberta); key('alt-f9'); time.sleep(MS / 1000); ctl('focus', U); time.sleep(.2); key('alt-f9'); check('e ao contrario', end() == fechada, by(U))
dbl(u.x + 38, u.y + 18); check('duplo clique no icone restaura', end() == aberta, by(U))
key('alt-f9', 'meta_l-2'); time.sleep(.3); key('meta_l-1'); check('trocar de desktop no meio', end() == fechada, st()); put(); time.sleep(MS / 1000)
key('alt-f9', 'meta_l'); time.sleep(.3); key('esc'); check('abrir a tela de desktops no meio', end() == fechada, st())
for onde, espera, dy in (('no conteudo', 1.9, 60), ('na moldura', 2.8, 17)): # bem devagar, para dar tempo de acertar
    ini('animation', 'off'); put(); ini('animation', 5000); key('alt-f9'); time.sleep(espera); t = title(grab()); click(t[0] + 55, t[1] + dy); s = st(); check(f'clicar nela no caminho, {onde}, nao a traz de volta', 'm' in by(U, s).fl, (t, s))
ini('animation', 'off'); ini('animation', MS)
ctl('focus', U); time.sleep(.2); ctl('minimize', U); ctl('close', U); s = wait(lambda s: not by(U, s)); check('fechar no meio do caminho', not by(U, s), s)
# nada de trabalho depois, nem quando ela saiu de vista no meio
ctl('minimize', D); key('meta_l-2'); time.sleep(MS / 1000 + .8)
def cpu(): return int(sh("cut -d' ' -f14,15 /proc/$(pgrep -x w31-wm)/stat | tr ' ' +").strip().split('+')[0])
a = cpu(); time.sleep(3); b = cpu(); check('terminada a animacao, o window manager dorme', b - a <= 3, b - a)
sh('w31ctl desktop 1; pkill -x foot'); restore(); finish()
