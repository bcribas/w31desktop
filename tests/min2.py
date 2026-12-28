# Minimizar e restaurar, segunda parte: na velocidade normal, tela cheia, dialogos, as vagas dos icones e a interface em 200%.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
backup(); sh('killapps; rm -f ~/.config/w31/wm.ini; w31ctl reload; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); app a foot -T um; app b foot -T dois'); wait(lambda s: all(named(n, s) and named(n, s).w for n in ('um', 'dois')), 6)
GREEN = (0, 128, 128); U, D = named('um').id, named('dois').id; P = next(w for w in st().all if w.app == 'w31-progman').id
def by(i, s=None): return next((w for w in (s or st()).all if w.id == i), None)
def pic(): time.sleep(.8); return grab().crop((0, 30, W, H)).tobytes()
def ctl(c, i): sh(f'w31ctl win-{c} {i}')
def put(): sh(f"w31ctl win-focus {U}; w31ctl win-at {U} 700 200 600 400; w31ctl win-at {D} 60 100 500 300; w31ctl win-focus {D}; w31ctl win-focus {U}"); time.sleep(.6)
# ---- cada icone na sua vaga: nem sobre o Program Manager, nem sobre quem ocupou a antiga enquanto a janela estava aberta
def vagas(): return [(w.x, w.y) for w in st().all if 'm' in w.fl]
put(); ctl('minimize', U); v = vagas(); check('o icone nao cobre o do Program Manager', len(v) == 2 and len(set(v)) == 2, st().all)
ctl('focus', U); ctl('minimize', D); ctl('minimize', U); v = vagas(); check('tres minimizadas, tres lugares', len(v) == 3 and len(set(v)) == 3, st().all)
a = by(U); ctl('focus', U); time.sleep(.5); ctl('minimize', U); b = by(U); check('volta ao mesmo lugar, se livre', (a.x, a.y) == (b.x, b.y), (a, b)); ctl('focus', D)
ctl('focus', P); time.sleep(.5); sh('w31ctl desktop 2; app c foot -T tres'); wait(lambda s: named('tres', s) and named('tres', s).w, 6); ctl('minimize', named('tres').id); ctl('minimize', P); p, t = by(P), named('tres'); check('nem o Program Manager sobre o de outro desktop', (p.x, p.y) != (t.x, t.y) and len(set(vagas())) == 3, st().all); sh('w31ctl desktop 1')
# ---- na velocidade normal: ida e volta iguais ao sem animacao
fim = {}
for m in ('off', 'normal'):
    ini('animation', m); put(); o = fim[m] = [pic()]
    key('alt-f9'); o.append(pic()); ctl('focus', U); o.append(pic())
    key('meta_l-d'); o.append(pic()); key('meta_l-d'); o.append(pic())
    key('meta_l-f11'); time.sleep(.5); ctl('minimize', U); o.append(pic()); ctl('focus', U); time.sleep(.6); o.append('F' in by(U).fl and grab().getpixel((5, 5)) != GREEN); key('meta_l-f11'); o.append(pic())
for n, a, b in zip(('partida', 'minimizar', 'restaurar', 'mostrar o fundo', 'trazer tudo de volta', 'minimizar da tela cheia', 'voltar a tela cheia', 'sair da tela cheia'), fim['off'], fim['normal']): check(f'{n}: igual ao sem animacao', a == b and a)
# ---- dialogo: some com a dona e volta depois dela
def cinza(d): return count(grab(), (192, 192, 192), (d.x, d.y, d.x + d.w, d.y + d.h)) / d.w / d.h
ctl('focus', P); time.sleep(.6); key('alt-f', 'r'); s = wait(lambda s: sum(w.app == 'w31-progman' for w in s.all) == 2); d = next((w for w in s.all if w.app == 'w31-progman' and w.id != P), None); check('ha um dialogo aberto', d, s.all)
if d:
    com = pic(); g = cinza(d); ini('animation', 2500); ctl('minimize', P); time.sleep(.1); a = cinza(d); time.sleep(2.8); b = cinza(d); ctl('focus', d.id); time.sleep(.2); c = cinza(d); time.sleep(2.8)
    check('o dialogo some com a dona e so volta quando ela chega', g > .02 and max(a, b, c) < g / 2, (g, a, b, c)); check('os dois voltam como estavam', pic() == com, st().all); key('esc'); s = wait(lambda s: not by(d.id, s)); check('e o dialogo responde', not by(d.id, s), s.all)
# ---- 200%: o mesmo caminho, na vaga maior
ctl('minimize', P); ini('animation', 'off'); ini('zoom', 2); put(); a = pic(); ctl('minimize', U); b = pic(); ini('animation', 1500); ctl('focus', U); time.sleep(1.5); c = pic(); ctl('minimize', U); time.sleep(.1); m = grab().crop((0, 30, W, H)).tobytes(); time.sleep(1.5); e = pic(); check('em 200%: passa pelo meio e termina igual', a == c and b == e and m not in (a, b), (a == c, b == e))
ini('zoom', 1); time.sleep(.5); T = named('tres').id; ctl('minimize', T); ctl('minimize', P); ctl('minimize', U); sh(f'w31ctl win-send {U} 2; w31ctl desktop 2'); time.sleep(.8); v = [(w.x, w.y) for w in st().all if 'm' in w.fl and w.id in (U, T, P)]; check('mandada ja minimizada para outro desktop, acha outra vaga', len(v) == 3 and len(set(v)) == 3, st().all)
sh('pkill -x foot'); restore(); finish()
