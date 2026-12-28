# Botao de ligar (o de verdade, por ACPI): pergunta, cada escolha, tela apagada, trancado, programa que nao quer fechar, reiniciar
from lib import *
PW = 'teste31'
status = lambda: qmp.q('query-status')['status']
locked = lambda: bool(sh('pgrep -x swaylock').strip())
ours = lambda: 'handle-power-key' in sh('systemd-inhibit --list --no-pager --no-legend')
def press(): qmp.q('system_powerdown'); time.sleep(.6)
dlg = lambda: named('Shut Down')
def choose(b): sh(f'printf "power-button = {b}\\n" > ~/.config/w31/power.ini'); time.sleep(.5)
sh('touch ~/w31-sem-cursor; bash ~/w31/tests/guest-session.sh >/dev/null 2>&1') # ver lid1.py: suspender em VM
backup(); sh(f'echo dev:{PW} | sudo chpasswd 2>/dev/null; rm -f ~/.config/w31/power.ini; w31ctl desktop 1; killapps; app t1 foot; waitwin 1; sleep 1')
check('a barra segura o botao', until(ours), sh('systemd-inhibit --list --no-pager'))
h = heard('sleep 1.2; true', 1); press(); check('pergunta em vez de desligar', until(dlg, 3) and status() == 'running', st()); time.sleep(.4); shot('desligar')
d = dlg(); check('no meio da tela', d and abs(d.x + d.w / 2 - 800) < 4, d); press(); check('apertar de novo nao abre outra', len([w for w in st().all if w.title == 'Shut Down']) == 1, st())
key('esc'); check('Esc desiste', until(lambda: not dlg(), 2)); check('e o foco volta', wait(lambda s: s.focus and s.focus.app == 'foot').focus, st())
press(); until(dlg, 3); key('alt-l'); check('Bloquear', until(locked)); time.sleep(.6); key(*PW, 'ret'); until(lambda: not locked()); time.sleep(.4)
sh('touch $XDG_RUNTIME_DIR/w31-dark'); press(); time.sleep(.6); check('tela apagada: so acende', not dlg()); sh('rm -f $XDG_RUNTIME_DIR/w31-dark')
choose('none'); press(); time.sleep(.6); check('"nao fazer nada"', not dlg() and ours() and status() == 'running'); choose('off'); check('"desligar": quem cuida e o sistema', until(lambda: not ours(), 3)); choose('ask'); check('de volta a pergunta', until(ours, 3))
# Desligar com um programa teimoso aberto
sh('''cat > ~/teimoso.py <<'P'
import gi; gi.require_version('Gtk', '3.0')
from gi.repository import Gtk
w = Gtk.Window(title='Teimoso'); w.connect('delete-event', lambda *a: True); w.add(Gtk.Label(label='nao salvo')); w.show_all(); Gtk.main()
P
app t2 python3 ~/teimoso.py; waitwin 2; sleep .5'''); press(); until(dlg, 3); key('alt-d'); time.sleep(2.6); shot('desligar-espera'); s = st()
check('fecha os outros e espera o que nao fechou', s['foot'] is None and named('Teimoso', s) and named('Shut Down', s) and status() == 'running', s); key('esc'); time.sleep(2); check('cancelar: continua tudo', status() == 'running' and named('Teimoso') and not dlg(), st()); sh('systemctl --user stop app-t2; rm -f ~/teimoso.py')
# reiniciar de verdade (antes de suspender: depois, esta VM nem desliga direito, por causa do virtio_gpu)
boot = sh('touch ~/w31-sem-cursor; sync; cat /proc/sys/kernel/random/boot_id'); press(); until(dlg, 3); key('alt-r'); time.sleep(6); hang_up()
check('Reiniciar reinicia', until(lambda: boot_id() not in ('', boot), 50)); subprocess.run(SSH + ['bash ~/w31/tests/guest-session.sh >/dev/null 2>&1']); check('e a sessao sobe de novo', until(lambda: sh('w31ctl list').startswith('desk'), 10)); check('com a trava do botao', until(ours, 8)); time.sleep(1)
# trancado nao ha o que perguntar: suspende, e volta trancado
key('meta_l-l'); until(locked); time.sleep(.8); press(); check('trancado: suspende', until(lambda: status() == 'suspended', 40), status()); time.sleep(1); qmp.q('system_wakeup'); time.sleep(3); check('volta trancado', until(locked)); time.sleep(.5); key(*PW, 'ret'); check('e a senha abre', until(lambda: not locked())); time.sleep(.5)
time.sleep(3); key('power'); check('depois de acordar o botao volta a perguntar', until(dlg, 4)); key('esc'); time.sleep(.4)
restore(); sh('rm -f ~/w31-sem-cursor'); renew(); finish()
