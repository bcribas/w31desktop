# Abre cada assunto do Painel de Controle e fotografa so a janela (para conferir a olho).
from lib import *
import os, subprocess; os.makedirs(ROOT + '/tests/out/ctl', exist_ok=True)
ids = sys.argv[1:] or 'color fonts desktop mouse pointer keyboard shortcuts printers network bluetooth sound display power datetime international programs notifications system gnome'.split()
sh('w31ctl desktop 1; killapps')
def grab(name, w):
    p = subprocess.run(SSH + [f'. ~/w31/tests/env.sh; grim -g "{w.x-5},{w.y-24} {w.w+10}x{w.h+29}" -'], capture_output=True).stdout
    open(f'{ROOT}/tests/out/ctl/{name}.png', 'wb').write(p)
if not sys.argv[1:]:
    sh('app ctl w31-control'); s = wait(lambda s: s['w31-control'] and s['w31-control'].w); time.sleep(.5); grab('_janela', s['w31-control']); sh('systemctl --user stop app-ctl'); wait(lambda s: not s.wins)
for i in ids:
    sh(f'app ctl env LANG=pt_BR.UTF-8 LC_ALL= w31-control {i}'); s = wait(lambda s: s['w31-control'] and s['w31-control'].w); time.sleep(1.2)
    w = st()['w31-control']
    if w: grab(i, w); print(i, w)
    else: print(i, 'NAO ABRIU')
    sh('systemctl --user stop app-ctl'); wait(lambda s: not s.wins)
print(sh('cat ~/asan* ~/ubsan* 2>/dev/null | head -60'))
