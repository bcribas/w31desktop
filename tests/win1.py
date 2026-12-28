# Onde as janelas ficam: desktops que sobrevivem a tudo (configuracao, reinicio, queda do window manager), metades, quartos e o organizador.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
backup()
sh('pkill -x foot; rm -f ~/.config/w31/wm.ini; w31ctl reload')
B, T = 5, 19 # borda e titulo
# ---- cinco terminais em cinco desktops
for i in range(1, 6): sh(f'w31ctl desktop {i}; app f{i} foot -T jan{i}'); wait(lambda s: named(f'jan{i}', s) and named(f'jan{i}', s).w, 6)
def where(s=None): s = s or st(); return {w.title: w.desk for w in s.all if w.title.startswith('jan')}
want = {f'jan{i}': i for i in range(1, 6)}
check('uma janela em cada desktop', where() == want, where())
pid = lambda: sh('pgrep -x w31-wm').strip()
p0 = pid()
sh("""mkdir -p ~/.config/w31; cp /usr/share/w31/wm.ini ~/.config/w31/
p() { sed -i "/^$2 *=/d" ~/.config/w31/$1; sed -i "1i $2 = $3" ~/.config/w31/$1; w31ctl reload; sleep .4; }
p wm.ini desktop 404080; p wm.ini font 'Liberation Sans'; p wm.ini zoom 1.5; p wm.ini zoom 1; printf '[colors]\\nactivetitle = 800000\\n' > ~/.config/w31/colors.ini; w31ctl reload""")
time.sleep(.6)
check('mudar cor, fonte e tamanho nao reinicia o window manager', pid() == p0, (p0, pid())); check('nem tira as janelas dos seus desktops', where() == want, where())
sh('w31ctl restart'); time.sleep(1.5); s = wait(lambda s: where(s) == want, 5); check('reiniciar o window manager mantem os desktops', where(s) == want and s.cur == 5, s)
for k in range(3):
    sh('pkill -KILL -x w31-wm'); time.sleep(1.5); s = wait(lambda s: where(s) == want, 5); check(f'o window manager caiu (vez {k + 1}): desktops mantidos', where(s) == want, s)
check('e o desktop atual tambem', st().cur == 5, st())
for i in range(1, 6): sh(f'w31ctl win-close {named(f"jan{i}").id}')
wait(lambda s: not where(s))
# ---- metades e quartos pelo teclado
sh('w31ctl reload; app a foot -T alvo'); w = wait(lambda s: named('alvo', s) and named('alvo', s).w, 6); w = named('alvo')
sh(f'w31ctl win-at {w.id} 300 200 600 400'); time.sleep(.4); r0 = named('alvo'); r0 = (r0.x, r0.y, r0.w, r0.h)
def outer(t='alvo'): w = named(t); return (w.x - B, w.y - B - T, w.x + w.w + B, w.y + w.h + B)
def near(a, b, tol=14): return all(abs(x - y) <= tol for x, y in zip(a, b)) # o terminal anda de letra em letra
TL, TR, BL, BR = (0, 0, W / 2, H / 2), (W / 2, 0, W, H / 2), (0, H / 2, W / 2, H), (W / 2, H / 2, W, H)
def ck(n, k, r): key(k); time.sleep(.45); check(n, near(outer(), r), (outer(), r))
ck('Super+Ctrl+U: canto superior esquerdo', 'meta_l-ctrl-u', TL)
ck('Super+Ctrl+I: canto superior direito', 'meta_l-ctrl-i', TR)
ck('Super+Ctrl+J: canto inferior esquerdo', 'meta_l-ctrl-j', BL)
ck('Super+Ctrl+K: canto inferior direito', 'meta_l-ctrl-k', BR)
ck('Super+Ctrl+Cima: metade de cima', 'meta_l-ctrl-up', (0, 0, W, H / 2))
ck('Super+Ctrl+Baixo: metade de baixo', 'meta_l-ctrl-down', (0, H / 2, W, H))
ck('na metade de baixo, Super+Esquerda: o quarto', 'meta_l-left', BL); key('meta_l-down'); time.sleep(.4)
ck('Super+Esquerda: metade esquerda', 'meta_l-left', (0, 0, W / 2, H))
ck('depois Super+Cima: quarto de cima', 'meta_l-up', TL)
ck('depois Super+Direita: quarto do outro lado', 'meta_l-right', TR)
ck('depois Super+Baixo: a metade inteira', 'meta_l-down', (W / 2, 0, W, H))
ck('e Super+Baixo: quarto de baixo', 'meta_l-down', BR)
key('meta_l-down'); time.sleep(.5); w = named('alvo'); check('mais uma vez Super+Baixo: como era antes', (w.x, w.y, w.w, w.h) == r0, (w, r0))
key('meta_l-up'); time.sleep(.5); w = named('alvo'); check('Super+Cima: maximizada', 'M' in w.fl, w)
key('meta_l-down'); time.sleep(.5); w = named('alvo'); check('Super+Baixo: restaurada', 'M' not in w.fl and (w.x, w.y, w.w, w.h) == r0, (w, r0))
# ---- organizador: tudo que nao esta minimizado aparece
sh('app b foot -T outra; app c foot -T terceira; app m w31-mines; sleep 1; w31ctl reload'); s = wait(lambda s: named('terceira', s) and named('terceira', s).w and s['w31-mines'] and s['w31-mines'].w, 6)
sh(f"w31ctl win-minimize {named('outra').id}; w31ctl win-restore {next(w.id for w in st().all if w.app == 'w31-progman')}"); time.sleep(.5)
def boxes(): return {w.title or w.app: (w.x - B, w.y - B - T, w.x + w.w + B, w.y + w.h + B) for w in st().all if w.desk in (0, st().cur) and 'm' not in w.fl}
def free(bs): # nenhuma tapa outra
    v = list(bs.values()); return all(a[2] <= b[0] + 6 or b[2] <= a[0] + 6 or a[3] <= b[1] + 6 or b[3] <= a[1] + 6 for i, a in enumerate(v) for b in v[:i])
def inside(bs): return all(a[0] >= -1 and a[1] >= -1 and a[2] <= W + 1 and a[3] <= H + 1 for a in bs.values())
antes = {w.title: (w.x, w.y, w.w, w.h) for w in st().all}
for k, n in (('t', 'lado a lado'), ('v', 'colunas'), ('h', 'linhas'), ('m', 'a ativa grande')):
    key('meta_l-' + k); time.sleep(.7); bs = boxes(); check(f'{n}: as quatro a vista, sem se taparem', len(bs) == 4 and 'Program Manager' in bs and 'Minefield' in bs and inside(bs) and free(bs), bs)
check('a minimizada continua minimizada', 'm' in named('outra').fl)
m = st()['w31-mines']; check('a de tamanho fixo nao foi esticada', (m.w, m.h) == antes['Minefield'][2:], m)
key('meta_l-c'); time.sleep(.6); bs = boxes(); check('em cascata: todas dentro da tela', len(bs) == 4 and inside(bs), bs)
sh('systemctl --user stop app-m; pkill -x foot')
# a janela de senha, num computador ocupado, so avisa que tem tamanho fixo bem depois de abrir: vai para o meio, a nao ser que alguem ja a tenha movido
meio = lambda w: w and abs(w.x + w.w / 2 - 800) < 3 and abs(w.y + w.h / 2 - 500) < 3
sh('app t python3 ~/w31/tests/late.py; waitwin 1'); a = until(lambda: named('tarde'), 5); check('ao abrir, em cascata', a and not meio(a), a); check('vira de tamanho fixo mais tarde: vai para o meio', until(lambda: meio(named('tarde')), 4), named('tarde')); sh('systemctl --user stop app-t; sleep .4')
sh('app t python3 ~/w31/tests/late.py; waitwin 1'); a = until(lambda: named('tarde'), 5); drag(a.x + 150, a.y - 10, a.x + 350, a.y + 90); b = named('tarde'); time.sleep(2.2); c = named('tarde'); check('se alguem ja a moveu, fica onde esta', b.x > a.x + 100 and (c.x, c.y) == (b.x, b.y), (a, b, c)); sh('systemctl --user stop app-t')
restore(); finish()
