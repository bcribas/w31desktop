# A sessao aguenta tombos: um segundo window manager nao rouba o lugar; o river morto de repente nao deixa nada que atrapalhe a sessao seguinte
from lib import *
one = lambda: [x for x in 'river w31-wm w31-bar w31-progman swayidle'.split() if sh(f'pgrep -xc {x}').strip() != '1']
rv = lambda: sh('pgrep -xo river').strip(); alive = lambda: sh('w31ctl list').startswith('desk')
sh('w31ctl desktop 1; killapps; app t1 foot; waitwin 1'); check('ponto de partida', alive() and not one(), one())
sh('(w31-wm > ~/wm2.log 2>&1; echo saiu $? >> ~/wm2.log) &'); ok = True
for _ in range(14): time.sleep(.25); ok &= alive()
r = sh('cat ~/wm2.log; rm ~/wm2.log'); check('outro window manager desiste', 'saiu 1' in r, r); check('e o da sessao respondeu o tempo todo', ok and st()['foot'], st())
a = rv(); inner = sh('pgrep -P ' + a).strip(); sh('w31ctl desktop 1; pkill -KILL -x w31-wm; sleep 1.5'); check('o window manager cai e volta com as janelas', alive() and st()['foot'] and rv() == a, st())
sh('systemctl --user stop app-t1; pkill -KILL -x river'); check('o river cai: ha uma sessao nova', until(lambda: rv() not in ('', a) and alive(), 25)); b = rv(); time.sleep(1); left = sh(f'ps -o pid=,args= -p {inner.split()[0]}').strip() if inner else 'sem inner'; check('nada da antiga ficou', 'w31-session' not in left and left != 'sem inner', left)
ok = all([(time.sleep(.5), alive())[1] for _ in range(26)]); check('a nova fica de pe e responde', ok and rv() == b, (ok, b, rv())); check('um de cada programa', not one(), (one(), sh('ps -eo pid,ppid,etimes,args | grep -E "w31|river" | grep -v grep'))); shot('ses-nova'); finish()
