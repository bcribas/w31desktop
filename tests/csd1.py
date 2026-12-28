# Programas GNOME: a nossa moldura responde inteira (eles tem uma faixa invisivel em volta da janela), e acentos e tecla compor funcionam em todos.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
backup(); sh('killapps; pkill -x ptyxis; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); cp /usr/share/w31/wm.ini ~/.config/w31/wm.ini; printf "\\n[input]\\nxkb-layout = br\\nxkb-options = compose:ralt\\n" >> ~/.config/w31/wm.ini; w31ctl reload'); time.sleep(.8)
def by(i): return next((w for w in st().wins if w.id == i), None)
def put(i): sh(f'w31ctl win-at {i} 300 200 700 450; w31ctl win-focus {i}'); time.sleep(.35)
def abre(u, cmd): # como a sessao abre: com o ambiente dela
    antes = {w.id for w in st().wins}; sh(f'app {u} {cmd}'); s = wait(lambda s: any(w.id not in antes and w.w for w in s.wins), 12); time.sleep(1.8); return next((w for w in s.wins if w.id not in antes), None)
# ---- a moldura
sh('app fundo foot -T fundo'); f = wait(lambda s: named('fundo', s) and named('fundo', s).w, 8); f = named('fundo').id; sh(f'w31ctl win-at {f} 100 60 1200 800')
p = abre('pt', 'ptyxis --standalone').id
r = []
for dy in range(1, 20, 3): put(p); drag(700, 200 - dy, 760, 260 - dy); w = by(p); r.append((dy, w.x - 300, w.y - 200))
check('Ptyxis: arrasta por qualquer altura do titulo', all(x[1:] == (60, 60) for x in r), r)
for nome, dx, letra in (('minimizar', 28, 'm'), ('maximizar', 9, 'M')):
    r = []
    for dy in (2, 6, 10, 14, 18):
        put(p); click(1000 - dx, 200 - dy); r.append((dy, by(p).fl)); sh(f'w31ctl win-restore {p}'); time.sleep(.35)
    check(f'Ptyxis: {nome} em qualquer altura do botao', all(letra in x[1] for x in r), r)
put(p); click(310, 190); time.sleep(.4); im = grab(); check('Ptyxis: o menu de controle abre', count(im, (0, 0, 0), (296, 200, 420, 360)) > 100); key('esc')
put(p); drag(1002, 400, 1052, 400); w = by(p); check('Ptyxis: a borda redimensiona', w.x == 300 and 745 <= w.w <= 752, w)
put(p); click(1010, 400); s = st(); check('logo depois da borda ja e\' a janela de tras', 'f' in by(f).fl, s)
sh(f'w31ctl win-close {f}'); time.sleep(.4)
# ---- acentos: compor + ' + a, til + a, agudo + e
def digita(): key('alt_r', 'grave_accent', 'a'); key('apostrophe', 'a'); key('bracket_left', 'e')
put(p); sh('rm -f ~/acentos'); typ('cat '); key('shift-dot'); typ('acentos'); key('ret'); digita(); key('ret', 'ctrl-d'); r = until(lambda: sh('cat ~/acentos').strip(), 2); check('Ptyxis: compor e acentos mortos', r == 'áãé', r); sh('systemctl --user stop app-pt')
qt = sh("find /usr/lib64/qt6/examples -type f -perm -u+x -name 'lineedits*' | head -1").strip()
for nome, cmd, em in (('GTK 3', 'python3 /home/dev/w31/tests/entry.py 3', None), ('GTK 4', 'python3 /home/dev/w31/tests/entry.py 4', None), ('Qt 6', qt, (100, 86))):
    if not cmd: print(f'(sem programa de {nome} na VM)'); continue
    w = abre('campo', cmd)
    if em: click(w.x + em[0], w.y + em[1])
    sh('printf nada | wl-copy >/dev/null 2>&1'); digita(); key('ctrl-a', 'ctrl-c'); r = until(lambda: (lambda t: t if t != 'nada' else '')(sh('timeout 2 wl-paste').strip()), 2); check(f'{nome}: compor e acentos mortos', r == 'áãé', r); sh('systemctl --user stop app-campo'); time.sleep(.3)
check('o ajuste vale para o que a sessao abrir', 'GTK_IM_MODULE=gtk-im-context-simple' in sh('systemctl --user show-environment; tr "\\0" "\\n" < /proc/$(pgrep -x w31-wm)/environ'))
sh('pkill wl-copy; killapps'); restore(); finish()
