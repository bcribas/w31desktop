# Capturas dos temas: GTK 3, GTK 4, libadwaita, Qt e Emacs. So confere que abrem sem avisos de CSS; o olho julga o resto.
from lib import *
sh('killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman)')
apps = [('g3', 'gtk3-widget-factory', 0, 40, 800, 720), ('nm', 'nm-connection-editor', 810, 40, 420, 380), ('pv', 'pavucontrol', 810, 460, 720, 380)]
def round_(name, apps):
    sh('killapps\n' + '\n'.join(f'app {u} {c}' for u, c, *_ in apps) + f'\nwaitwin {len(apps)}; sleep 1.2')
    ws = st().wins; print(ws)
    for u, c, x, y, w, h in apps:
        pid = sh(f'systemctl --user show -p MainPID --value app-{u}').strip()
        m = [v for v in ws if any(k in v.app.lower() for k in KEYS.get(u, [u]))]
        if m: sh(f'w31ctl win-at {m[0].id} {x} {y} {w} {h}')
    time.sleep(.8); shot(name)
    e = sh('for u in ' + ' '.join(a[0] for a in apps) + '; do journalctl --user -u app-$u --since -20s --no-pager -o cat; done | grep -iE "theme pars" | grep -v "Failed to import"')
    check(f'{name}: sem erros de CSS', not e.strip(), e[:1500])
KEYS = dict(g3=['widget'], nm=['nm-'], pv=['pavu'], ad=['adw'], te=['texteditor'], pt=['ptyxis'], na=['nautilus'], em=['emacs'], qt=['qt', 'widgets', 'gallery', 'dialog'], g4=['pavu'])
round_('tema-gtk3', apps)
round_('tema-adw', [('ad', 'adwaita-1-demo', 0, 40, 700, 560), ('te', 'gnome-text-editor --standalone', 720, 40, 560, 420), ('pt', 'ptyxis --standalone', 720, 490, 640, 420), ('na', 'nautilus --new-window', 0, 640, 700, 320)])
qt = sh('ls /usr/lib64/qt6/examples/widgets/*/*/standarddialogs /usr/lib64/qt6/examples/widgets/*/*/stylesheet /usr/lib64/qt6/examples/widgets/*/*/gallery 2>/dev/null; find /usr/lib64/qt6/examples -type f -perm -1 | head -60').split()
g = next((q for q in qt if q.endswith('/gallery') or q.endswith('/styles')), next((q for q in qt if 'dialogs' in q or 'tabdialog' in q), qt[0] if qt else None)); print(g)
if g: KEYS['qt'] = [os.path.basename(g)]
round_('tema-outros', [('em', 'emacs', 720, 40, 700, 600)] + ([('qt', g, 0, 40, 700, 560)] if g else []))
finish()
