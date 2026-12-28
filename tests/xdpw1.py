# Ciclos de compartilhamento no Chromium (previa -> enviar -> parar): conta quedas do xdg-desktop-portal-wlr.
from lib import *
sh('''systemctl --user reset-failed xdg-desktop-portal-wlr; systemctl --user restart xdg-desktop-portal-wlr xdg-desktop-portal; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); date +%s > ~/t0
app http python3 -I ~/w31/tests/srv.py; app anim foot sh -c 'while :; do date +%N; sleep .02; done'; waitwin 1; w31ctl win-at $(idof 'foot.foot') 20 600 500 300
app cr chromium-browser --no-first-run --hide-crash-restore-bubble --user-data-dir=$HOME/crprof --ozone-platform=wayland http://localhost:8000/share.html; waitwin 2; sleep 1.5; w31ctl win-at $(idof hrom) 700 60 640 500''')
def ask():
    if wait(lambda s: s['w31-share'] and s['w31-share'].w, 3)['w31-share']: time.sleep(.15); key('ret')
def title(): return next((w.title for w in st().wins if 'hrom' in w.app), '')
good = bad = 0; N = 6
for i in range(N):
    click(1000, 400); time.sleep(.9); click(1204, 240); ask(); time.sleep(1.2); click(1261, 511); ask(); t0 = time.time()
    while 'SHARE OK' not in title() and time.time() - t0 < 7: time.sleep(.2)
    r = 'SHARE OK' in title(); good += r; print(f'ciclo {i}: {title()[:40]} em {time.time() - t0:.1f}s', flush=True)
    if not r:
        shot(f"xdpw-falha{i}"); bad += 1
        if bad == 2: break # ja sabemos: nao gasta o minuto
    sh('w31ctl win-focus $(idof hromium-browser)'); key('f5'); time.sleep(.8)
n = int(sh("journalctl --user --since @$(cat ~/t0) --no-pager -o cat -u xdg-desktop-portal-wlr | grep -c 'status=11/SEGV'") or 0)
print(sh('rpm -q xdg-desktop-portal-wlr').strip(), f'{good}/{N} compartilhamentos, {n} quedas')
check('xdpw nao cai', n == 0, n); check('todos os ciclos compartilham', good == N, good); finish()
