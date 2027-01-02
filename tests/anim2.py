# Animacoes, segunda parte: a tela de desktops sem restos, e nada de trabalho quando tudo parou.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
backup(); sh('killapps; rm -f ~/.config/w31/wm.ini; w31ctl reload; w31ctl win-minimize $(idof w31-progman); w31ctl desktop 1; app a foot -T um'); wait(lambda s: named('um', s) and named('um', s).w, 6)
sh('w31ctl desktop 2; app b foot -T dois'); wait(lambda s: named('dois', s) and named('dois', s).w, 6)
NAVY, GREEN = (0, 0, 128), (0, 128, 128)
def put(): sh(f"w31ctl desktop 1; w31ctl win-at {named('um').id} 300 200 600 400; w31ctl win-at {named('dois').id} 300 200 600 400; w31ctl win-focus {named('um').id}"); time.sleep(.5)
def bars(im, y): # trechos azuis (barra de titulo) nesta linha: [(inicio, fim)]
    out, a = [], None
    for x in range(W):
        n = im.getpixel((x, y)) == NAVY
        if n and a is None: a = x
        if not n and a is not None:
            if x - a > 15: out.append((a, x))
            a = None
    return out + ([(a, W)] if a is not None and W - a > 15 else [])
def still(dura=0): # espera a tela parar. dura: segundos da animacao, quando e' lenta: no comeco ela mal se mexe, e parecia ja ter acabado
    time.sleep(dura)
    a = grab().tobytes()
    for _ in range(40):
        time.sleep(.25); b = grab().tobytes()
        if a == b: return
        a = b
put()
# e a tela de desktops tambem: nenhum pedaco velho das miniaturas (o Program Manager perde o foco bem na hora em que ela abre)
pm = next(w for w in st().all if w.app == 'w31-progman').id; sh(f"w31ctl desktop 1; w31ctl win-minimize {named('um').id}; w31ctl win-restore {pm}; w31ctl win-focus {pm}"); move(1500, 900); fotos = {}
for m in ('off', 'normal', 'normal', 'normal', 600, 1000, 1500, 1500):
    ini('animation', m); sh(f'w31ctl win-focus {pm}'); time.sleep(.5); key('meta_l'); time.sleep(1.3 + (m if type(m) == int else 0) / 1000); fotos.setdefault('off' if m == 'off' else 'normal', []).append(grab()); key('esc'); time.sleep(.7)
from PIL import ImageChops
dif = [ImageChops.difference(fotos['off'][0], f).getbbox() for f in fotos['normal']]; check('a tela de desktops termina igual a sem animacao', not any(dif), dif)
sh(f"w31ctl win-minimize {pm}; w31ctl win-restore {named('um').id}"); time.sleep(.5)
# ---- parado nao gasta nada
def cpu(): return int(sh("cut -d' ' -f14,15 /proc/$(pgrep -x w31-wm)/stat | tr ' ' +").strip().split('+')[0])
time.sleep(1); a = cpu(); time.sleep(3); b = cpu(); check('sem animacao em curso o window manager dorme', b - a <= 3, b - a)
# a janela sai de vista no meio da animacao dela: nao pode sobrar trabalho
ini('animation', 1000); put(); key('meta_l-up'); time.sleep(.15); key('meta_l-2'); time.sleep(3); a = cpu(); time.sleep(3); b = cpu(); check('janela que saiu de vista no meio nao prende o window manager', b - a <= 3, b - a)
key('meta_l-1'); still(1); check('e volta ja no lugar', 'M' in named('um').fl and grab().getpixel((W - 20, H - 40)) != GREEN); key('meta_l-down'); still(1); ini('animation', 'normal')
# ---- janela minimizada desliza com o seu desktop
sh(f"w31ctl win-minimize {named('um').id}"); time.sleep(.5); ini('animation', 3000); i = named('um'); key('meta_l-2'); time.sleep(.15); im = grab(); still(3); check('o icone sai junto', im.crop((i.x, i.y, i.x + 60, i.y + 40)).tobytes() != None and named('um').fl.startswith('m')); key('meta_l-1'); still(3)
check('e volta ao lugar', len(grab().crop((i.x, i.y, i.x + 60, i.y + 40)).getcolors(9999)) > 4)
sh('pkill -x foot'); restore(); finish()
