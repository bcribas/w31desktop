# Resistencia com os binarios do pacote (sem ASan), entrando pelo GDM: memoria antes e depois de centenas de eventos.
from lib import *
from tela import tela
if not sh('pgrep -x river').strip():
    click(800, 449); time.sleep(2); click(760, 537); key(*'teste31', 'ret')
    e = time.time() + 20
    while not sh('w31ctl list').strip() and time.time() < e: time.sleep(.5)
    time.sleep(3)
def rss(): return {p: int(sh(f"awk '/^Pss:/{{print $2}}' /proc/$(pgrep -x {p})/smaps_rollup") or 0) for p in ('w31-wm', 'w31-bar', 'w31-progman')}
load = '''for i in $(seq 1 25); do for j in 1 2 3 4; do notify-send -t 200 "Aviso $i.$j" "texto do aviso"; done
w31ctl desktop $((i % 3 + 1)); foot -T "j$i" sleep .5 & w31ctl overview; sleep .12; w31ctl overview; w31ctl tasks; sleep .05; w31ctl tasks; done; wait; w31ctl desktop 1'''
sh(load); a = rss(); t = time.time(); sh(load); sh(load); time.sleep(1.5); b = rss()
print('KB antes', a, 'depois de 200 avisos, 50 janelas, 50 visoes gerais', b, f'{time.time() - t:.0f}s')
for p in a: check(f'{p}: memoria estavel', 0 < b[p] < a[p] * 1.15 + 1500, (a[p], b[p]))
check('ninguem caiu', sh('coredumpctl list --no-pager 2>/dev/null | grep -c w31').strip() in ('', '0'), sh('coredumpctl list --no-pager | tail -3'))
finish()
