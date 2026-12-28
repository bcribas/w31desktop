# 12 desktops com janelas de verdade, miniaturas ao vivo e custo de CPU.
from lib import *
sh('''killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman)
app fx firefox --new-window "data:text/html,<body style='background:gold;font:60px serif'><h1>Firefox</h1><p id=t></p><script>setInterval(()=>t.textContent=new Date().toISOString(),100)</script>"; waitwin 1
w31ctl desktop next; app em emacs; waitwin 2
w31ctl desktop next; app pt ptyxis --standalone; waitwin 3
w31ctl desktop next; app tg Telegram; waitwin 4''')
sh('n=4; for i in 5 6 7 8 9 10 11 12; do w31ctl desktop next; app f$i foot -T "terminal $i" sh -c "while :; do date +%N; sleep .2; done"; n=$((n+1)); waitwin $n; done')
s = st(); check('12 desktops ocupados + 1 vazio', s.n == 13 and len(s.wins) == 12, s)
sh('w31ctl desktop 1; sleep 1'); 
def cpu(): # segundos de CPU gastos por (wm, river)
    return [sum(map(int, l.split()[13:15])) / 100 for l in sh('cat /proc/$(pgrep -x w31-wm)/stat /proc/$(pgrep -x river)/stat').splitlines()]
c0 = cpu(); time.sleep(3); c1 = cpu(); key('meta_l'); time.sleep(1); shot('ov12a'); c2 = cpu(); time.sleep(5); c3 = cpu(); shot('ov12b')
print('CPU parado  (wm, river): %.0f%% %.0f%%' % tuple((b - a) / 3 * 100 for a, b in zip(c0, c1)))
print('CPU overview(wm, river): %.0f%% %.0f%%' % tuple((b - a) / 5 * 100 for a, b in zip(c2, c3)))
from PIL import Image, ImageChops
a, b = (Image.open(f'{ROOT}/tests/out/ov12{x}.png').convert('RGB') for x in 'ab')
check('miniaturas mudam sozinhas (ao vivo)', ImageChops.difference(a, b).getbbox() is not None)
key('esc'); finish()
