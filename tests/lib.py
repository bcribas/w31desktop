# Biblioteca de testes no host: entrada real na VM (QMP) + comandos por ssh + verificacoes.
import json, os, re, socket, subprocess, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 1600, 1000
VM = int(os.environ.get('W31VM', 0)) # em qual das VMs
class Qmp:
    def __init__(s):
        k = socket.socket(socket.AF_UNIX); k.connect(ROOT + f'/vm/qmp{VM}.sock'); s.f = k.makefile('rw'); s.k = k
        s.f.readline(); s.q('qmp_capabilities')
    def q(s, c, **a):
        s.f.write(json.dumps({'execute': c, 'arguments': a}) + '\n'); s.f.flush()
        while True:
            r = json.loads(s.f.readline())
            if 'return' in r: return r['return']
            if 'error' in r: raise SystemExit(r['error'])
    def ev(s, *e): s.q('input-send-event', events=list(e)); time.sleep(.025)
    def move(s, x, y): s.ev(*[{'type': 'abs', 'data': {'axis': a, 'value': int((v + .5) * 32768 / m)}} for a, v, m in (('x', x, W), ('y', y, H))])
    def btn(s, d, b='left'): s.ev({'type': 'btn', 'data': {'button': b, 'down': d}})
    def key(s, k, d): s.ev({'type': 'key', 'data': {'down': d, 'key': {'type': 'qcode', 'data': k}}})
qmp = Qmp()
qmp.move(W - 9, H - 9); qmp.move(W - 5, H - 5) # numa sessao nova, ir para onde o tablet virtual ja estava nao gera evento nenhum
def move(x, y): qmp.move(x, y); time.sleep(.04)
def click(x, y, b='left', n=1):
    move(x, y)
    for _ in range(n): qmp.btn(True, b); qmp.btn(False, b)
    time.sleep(.25)
def dbl(x, y): click(x, y, n=2)
def drag(x1, y1, x2, y2, hold=False):
    move(x1, y1); qmp.btn(True); time.sleep(.06)
    for i in range(1, 11): qmp.move(x1 + (x2 - x1) * i / 10, y1 + (y2 - y1) * i / 10)
    time.sleep(.08)
    if not hold: qmp.btn(False); time.sleep(.25)
def key(*ks): # key('alt-f4', 'ret')
    for k in ks:
        p = k.split('-')
        for x in p: qmp.key(x, True)
        for x in reversed(p): qmp.key(x, False)
        time.sleep(.15)
SSH = ['ssh', '-q', '-i', ROOT + '/vm/key', '-p', str(2231 + VM), '-o', 'UserKnownHostsFile=' + ROOT + f'/vm/known_hosts{VM}', '-o', 'ControlMaster=auto',
       '-o', 'ControlPath=' + ROOT + f'/vm/ssh{VM}.ctl', '-o', 'ControlPersist=60', 'dev@127.0.0.1']
def sh(cmd): return subprocess.run(SSH + ['bash -s'], input='. ~/w31/tests/env.sh\n' + cmd, capture_output=True, text=True).stdout
class Win:
    def __init__(s, l):
        m = re.match(r'win (\S+) (\d+) (\S*) (-?\d+) (-?\d+) (\d+) (\d+) ([^\t]*)\t(.*)', l)
        s.id, s.desk, s.fl, s.x, s.y, s.w, s.h, s.app, s.title = m[1], int(m[2]), m[3], *map(int, m.groups()[3:7]), m[8], m[9]
    def __repr__(s): return f'<{s.app} d{s.desk} {s.fl} {s.x},{s.y} {s.w}x{s.h}>'
pm = 'pm' in sys.argv[0] # so os testes do Program Manager o enxergam
class State:
    def __init__(s, t):
        ls = t.splitlines()
        s.cur, s.n = map(int, ls[0].split()[1:]); s.all = [Win(l) for l in ls if l.startswith('win ')]; s.wins = [w for w in s.all if pm or w.app != 'w31-progman']
    def __getitem__(s, app): return next((w for w in s.wins if w.app == app), None)
    @property
    def focus(s): return next((w for w in s.wins if 'f' in w.fl), None)
    def __repr__(s): return f'desk {s.cur}/{s.n} {s.wins}'
def st(): return State(sh('w31ctl list'))
def wait(f, t=3):
    e = time.time() + t
    while True:
        s = st()
        if f(s) or time.time() > e: return s
        time.sleep(.1)
def shot(name):
    d = ROOT + '/tests/out'; os.makedirs(d, exist_ok=True)
    p = subprocess.run(SSH + ['. ~/w31/tests/env.sh; grim -'], capture_output=True).stdout
    open(f'{d}/{name}.png', 'wb').write(p)
fails = 0
def check(name, ok, info=''):
    global fails
    fails += not ok
    if not ok:
        try: shot(f'falhou-{os.path.basename(sys.argv[0])[:-3]}-{fails}') # a tela na hora da falha
        except Exception: pass
    print(('ok    ' if ok else 'FALHOU') + ' ' + name + ('' if ok else f'   {info}'), flush=True)
inicio = sh('date +%s').strip()
def finish():
    bad = sh('ls ~/asan* ~/ubsan* 2>/dev/null; cat ~/asan* ~/ubsan* 2>/dev/null | head -40; grep -aE "erro de protocolo|caiu" ~/w31.log')
    check('sem erros de memoria/protocolo', not bad.strip(), bad)
    glib = sh(f"(journalctl --user -b --since @{inicio} --no-pager -o short | grep -aoE ' w31-[a-z]+\\[[0-9]+\\]: .*'; cat ~/w31.log) | grep -aE '^ w31-.*assertion .* failed|^\\(w31-[a-z]+:[0-9]+\\): .*CRITICAL' | sort -u | head")
    check('nenhum programa nosso chamou uma biblioteca errado', not glib.strip(), glib) # o GLib so avisa e segue: foi assim que a frequencia do monitor se perdeu
    cut = sh('sort -u ~/textos.log 2>/dev/null; rm -f ~/textos.log'); check('todo texto coube no lugar', not cut.strip(), cut)
    print(f'{fails} falha(s)'); sys.exit(fails > 0)
# ---- usados pelas suites mais novas
def until(f, t=6):
    e = time.time() + t
    while not f() and time.time() < e: time.sleep(.12)
    return f()
def grab():
    import io
    from PIL import Image
    return Image.open(io.BytesIO(subprocess.run(SSH + ['. ~/w31/tests/env.sh; grim -'], capture_output=True).stdout)).convert('RGB')
def count(im, rgb, box=None): # quantos pontos dessa cor
    return next((n for n, c in ((im.crop(box) if box else im).getcolors(1 << 21) or []) if c == rgb), 0)
def cfg(f): return sh(f'cat ~/.config/w31/{f} 2>/dev/null')
def ctl(what=''): # abre um assunto do Painel e devolve a janela
    sh('systemctl --user stop app-ctl; app ctl w31-control ' + what); w = wait(lambda s: s['w31-control'] and s['w31-control'].w, 6)['w31-control']; time.sleep(.6); return w
def typ(t):
    for c in t: key({' ': 'spc', '-': 'minus', '/': 'slash', '.': 'dot', '~': 'shift-grave_accent', ',': 'comma'}.get(c, 'shift-' + c.lower() if c.isupper() else c))
def bar(): l = [x for x in sh('w31ctl list').splitlines() if x.startswith('bar ')]; return tuple(map(int, l[0].split()[1:])) if l else None
def named(t, s=None): return next((w for w in (s or st()).all if w.title == t), None) # janela pelo titulo
def heard(cmd, t=2.5): # roda na VM e diz que arquivos de som tocaram
    o = sh(f"( e=$(($(date +%s%N) + {int(t * 1e9)})); while [ $(date +%s%N) -lt $e ]; do pgrep -af '^(pw-play|paplay) '; sleep .03; done | sed 's/^[0-9]* pw-play //; s/^[0-9]* paplay //' | sort -u ) & sleep .15; {{ {cmd}\n}} >/dev/null 2>&1; wait")
    return [os.path.basename(x) for x in o.split('\n') if x]
def backup(): sh('[ -d ~/w31bak ] || { mkdir -p ~/w31bak ~/.config/w31; cp -a ~/.config/w31/. ~/w31bak/; }; find ~/.config/w31 -mindepth 1 -delete; cp -a ~/w31bak/. ~/.config/w31/') # se ja ha um, a suite anterior foi interrompida: volta a ele
def restore(): sh('systemctl --user stop app-ctl; find ~/.config/w31 -mindepth 1 -delete; cp -a ~/w31bak/. ~/.config/w31/ && rm -rf ~/w31bak; w31ctl reload; (setsid w31-idle >/dev/null 2>&1 &)')
# ---- reiniciar a VM
def boot_id(): return subprocess.run(SSH[:-1] + ['-o', 'ConnectTimeout=2', SSH[-1], 'cat /proc/sys/kernel/random/boot_id'], capture_output=True, text=True).stdout
def hang_up(): subprocess.run(SSH[:-1] + ['-O', 'exit', SSH[-1]], capture_output=True)
def renew(): # no finish(): a VM que ja suspendeu nao serve para as outras suites (defeito do virtio_gpu: a tela para e ela nem desliga)
    def go():
        b = boot_id(); sh('sync'); qmp.q('system_reset'); time.sleep(4); hang_up(); until(lambda: boot_id() not in ('', b), 50)
        subprocess.run(SSH + ['bash ~/w31/tests/guest-session.sh >/dev/null 2>&1'])
    import atexit; atexit.register(go)
# ---- touchpad de mentira (tests/touchpad.py): so aparece no primeiro uso
def pad(cmd=None, wait=True):
    if 'touchpad.py' not in sh('pgrep -af "^python3 .*touchpad.py$"'): sh('sudo udevadm control --reload; sudo setsid -f python3 ~/w31/tests/touchpad.py >/dev/null 2>&1; sleep 1.5')
    if cmd: sh(f'echo {cmd} > /run/touchpad'); time.sleep((float(cmd.split()[4]) if len(cmd.split()) > 4 else 290) / 1000 + .7 if wait else 0)
def ini(k, v, f='wm.ini'): # muda uma chave fora de secao e relê
    sh(f"mkdir -p ~/.config/w31; [ -e ~/.config/w31/{f} ] || cp /usr/share/w31/{f} ~/.config/w31/ 2>/dev/null || touch ~/.config/w31/{f}; sed -i '/^{k} *=/d' ~/.config/w31/{f}; sed -i '1i {k} = {v}' ~/.config/w31/{f}; w31ctl reload"); time.sleep(.4)
# ---- o cabo do monitor: cai() o desconecta e liga de novo, como faz sozinho um monitor que dorme. Antes, cabo(True); no fim, cabo(False)
REGRA = '/etc/udev/rules.d/99-w31-teste.rules'
def cabo(on):
    if on: sh(f'''echo 'SUBSYSTEM=="drm", ENV{{SYNTH_ARG_HOTPLUG}}=="1", ENV{{HOTPLUG}}="1"' | sudo tee {REGRA}; sudo udevadm control --reload''')
    else: sh(f'sudo rm -f {REGRA}; sudo udevadm control --reload'); renew() # o monitor da VM volta sem a lista de resolucoes, e so a recupera ao ligar: a suite seguinte sentiria falta
def cai(): # o kernel da' o conector por vazio, e depois procura de novo
    n = sh('grep -ac "Virtual-1. disconnected" ~/w31.log').strip()
    sh('''S=$(ls -d /sys/class/drm/card*-Virtual-1); C=$(dirname $(readlink -f $S)); ev() { echo "change $(cat /proc/sys/kernel/random/uuid) HOTPLUG=1" | sudo tee $C/uevent; }
echo off | sudo tee $S/status; ev; sleep .6; echo detect | sudo tee $S/status; ev; sleep .5'''); return sh('grep -ac "Virtual-1. disconnected" ~/w31.log').strip() != n
