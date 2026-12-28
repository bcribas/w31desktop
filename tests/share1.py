# Compartilhamento de tela de ponta a ponta com o nosso seletor.
from lib import *
print(sh('''mkdir -p ~/velho; mv ~/.config/xdg-desktop-portal-wlr ~/velho/ 2>/dev/null; mv ~/.config/xdg-desktop-portal ~/velho/ 2>/dev/null; mv ~/.config/systemd/user/xdg-desktop-portal-wlr.service.d ~/velho/ 2>/dev/null
systemctl --user daemon-reload; systemctl --user restart xdg-desktop-portal-wlr xdg-desktop-portal; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); rm -f ~/spike/up_*
cat ~/ff/user.js | grep -q permission.disabled || echo 'user_pref("media.navigator.permission.disabled", true);' >> ~/ff/user.js
app http python3 -I ~/spike/srv.py; app foot foot sh -c "while :; do date +%N; sleep .1; done"; waitwin 1; w31ctl win-at $(idof 'foot.foot') 900 500 500 300; w31ctl desktop next
app fx firefox --no-remote --profile ~/ff http://localhost:8000/share.html; waitwin 2
app cr chromium-browser --no-first-run --hide-crash-restore-bubble --user-data-dir=$HOME/crprof --ozone-platform=wayland http://localhost:8000/share.html; waitwin 3; sleep 2
w31ctl win-at $(idof firefox) 20 60 640 500; w31ctl win-at $(idof hrom) 700 60 640 500; sleep .5; w31ctl list'''))
def tit(k): return next((w.title for w in st().wins if k in w.app.lower() and 'SHARE' in w.title), '')
def share(k, x, y, what, name):
    click(x, y)
    if k == 'hrom': time.sleep(1.2); click(1204, 240); time.sleep(.5) # o Chromium tem um passo proprio: aba 'Entire Screen'
    s = wait(lambda s: s['w31-share'] and s['w31-share'].w, 5)
    if k == 'hrom' and not s['w31-share']: shot('seletor-cr'); print('chromium:', tit(k))
    check(f'{name}: o nosso seletor abre', s['w31-share'], s); time.sleep(.3); shot(f'seletor-{k}')
    if what: key(*['down'] * what)
    key('ret')
    if k == 'hrom': time.sleep(1.5); shot('chromium-escolhido'); click(1261, 511); wait(lambda s: s['w31-share'] and s['w31-share'].w, 4); time.sleep(.2); key('ret') # pergunta de novo ao enviar
    time.sleep(2.5); t = tit(k); check(f'{name}: recebendo quadros', 'OK' in t, t); print('  ', t)
share('firefox', 300, 400, 0, 'Firefox, tela inteira')
share('hrom', 1000, 400, 0, 'Chromium, tela inteira')
shot('compartilhando')
sh('app cast python3 ~/w31/tests/cast.py 3 ~/cast.png 3'); s = wait(lambda s: s['w31-share'] and s['w31-share'].w, 5); time.sleep(.2)
rows = [w for w in reversed(s.wins) if w.app != 'w31-share']; i = next((k for k, w in enumerate(rows) if w.app == 'foot'), 0) + 1
key(*['down'] * i); key('ret'); time.sleep(5)
o = sh('journalctl --user -u app-cast --since -15s --no-pager -o cat | tail -3'); check('janela de outro desktop pelo portal', 'OK 500x300' in o, o); print('  ', o.strip().splitlines()[-1:])
finish()
