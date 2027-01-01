"""w31-idle e w31-sound com programas de mentira no PATH: o que eles pediriam ao swayidle e ao tocador, para cada configuracao."""
import os, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); S = R + '/session/'; fails = 0
T = tempfile.mkdtemp(prefix='w31-teste-', dir=os.environ.get('TMPDIR', '/var/tmp'))
def check(n, ok, info=''):
    global fails; fails += not ok; print(('ok    ' if ok else 'FALHOU'), n, '' if ok else info, flush=True)
def put(n, d, x=False):
    p = os.path.join(T, n); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'w').write(d); os.chmod(p, 0o755 if x else 0o644); return p
def run(prog, *a, **e):
    env = {'HOME': T, 'XDG_CONFIG_HOME': T + '/cfg', 'XDG_RUNTIME_DIR': T + '/run', 'PATH': T + '/bin:/usr/bin:/bin', 'W31_SHARE': os.environ['W31_DATA'], 'W31_POWER_SUPPLY': T + '/bat', 'W31_SHELLS': '/dev/null', **e}
    if os.path.exists(T + '/log'): os.remove(T + '/log')
    r = subprocess.run(['bash', S + prog, *a], env=env, capture_output=True, text=True, timeout=30); return open(T + '/log').read() if os.path.exists(T + '/log') else '', r
def conf(f, t): put('cfg/w31/' + f, t)
try:
    for f in sorted(os.listdir(S)):
        t = open(S + f).read()
        if t.startswith('#!'): r = subprocess.run(['bash', '-n', S + f], capture_output=True, text=True); check('sintaxe de ' + f, not r.returncode, r.stderr)
    os.makedirs(T + '/run'); os.makedirs(T + '/bat')
    # cada chamada anotada numa escrita so: dois programas ao mesmo tempo (o som e o clarao da foto) nao se misturam na mesma linha
    for n in ('swayidle', 'pw-play', 'wlopm', 'systemctl', 'w31-lock', 'w31-saver', 'wpctl'): put('bin/' + n, f'#!/bin/bash\n[ {n} = wpctl ] && exit 0\nprintf -v l "%s|" {n} "$@"; echo "$l" >> {T}/log\n', True)
    # ---- w31-idle
    o, _ = run('w31-idle'); check('de fabrica: protetor aos 5, tranca aos 15, apaga aos 20', all(x in o for x in ('|timeout|300|w31-saver ', '|resume|w31-saver --stop|', '|timeout|900|w31-saver --lock || w31-lock|', '|timeout|1200|w31-idle --off|resume|w31-idle --on|')) and '--suspend' not in o, o)
    check('tranca antes de dormir', '|before-sleep|w31-saver --stop; w31-lock|' in o, o)
    conf('saver.ini', '[saver]\nname = none\ndelay = 5\n'); o, _ = run('w31-idle'); check('sem protetor', 'timeout|300' not in o and '|timeout|900|' in o, o)
    conf('saver.ini', '[saver]\nname = marquee\ndelay = 2\n[marquee]\ntext = name = none\nspeed = 5\n'); o, _ = run('w31-idle'); check('protetor aos 2 minutos', '|timeout|120|w31-saver ' in o, o)
    conf('saver.ini', '[saver]\nname = stars\ndelay = 1; rm -rf x\n'); o, _ = run('w31-idle'); check('valor estragado: vale o de fabrica', '|timeout|300|w31-saver ' in o and 'rm -rf' not in o, o)
    conf('power.ini', 'lock = 0\nscreen-off = 0\nsuspend-battery = 10\nsuspend-ac = 0\nlock-on-suspend = 0\nlid-ac = lock\npower-button = none\n'); o, _ = run('w31-idle'); check('Energia: so suspender na bateria', '|timeout|600|w31-idle --suspend battery|' in o and 'before-sleep' not in o and '--off' not in o and '--lock ||' not in o.split('lock|', 1)[1].split('|', 1)[1], o)
    o, _ = run('w31-idle', '--suspend', 'battery'); check('sem bateria nao suspende como se fosse', 'suspend' not in o, o)
    put('bat/AC/type', 'Mains\n'); put('bat/AC/online', '0\n'); put('bat/BAT0/type', 'Battery\n'); o, _ = run('w31-idle', '--suspend', 'battery'); check('fora da tomada, suspende', 'systemctl|suspend' in o, o)
    o, _ = run('w31-idle', '--suspend', 'ac'); check('e nao pela regra da tomada', 'suspend' not in o, o)
    put('bat/AC/online', '1\n'); o, _ = run('w31-idle', '--suspend', 'ac'); check('na tomada, pela regra dela', 'systemctl|suspend' in o, o)
    o, _ = run('w31-idle', '--off'); check('ao apagar, deixa a marca', 'wlopm|--off' in o and os.path.exists(T + '/run/w31-dark'), o); o, _ = run('w31-idle', '--on'); check('ao acender, tira', 'w31-lock|--wake' in o and not os.path.exists(T + '/run/w31-dark'), o)
    # ---- w31-session por fora: o ambiente que os programas recebem, e o que ela conserta ao entrar
    put('bin/river', f'#!/bin/bash\nenv > {T}/amb\n', True); put('cfg/w31/env', 'W31_THEME=0\n'); put('cfg/w31-mimeapps.list', '[Default Applications]\ntext/plain = a.desktop\ntext/x-csrc=b.desktop;c.desktop;\n# nota = fica\n[Added Associations]\napplication/x-a+b =c.desktop\n')
    def fora(**e): run('w31-session', **e); return dict(l.split('=', 1) for l in open(T + '/amb').read().splitlines() if '=' in l)
    e = fora(); check('acentos no GTK 4 e xdg-open pelo GIO', e.get('GTK_IM_MODULE') == 'gtk-im-context-simple' and e.get('DE') == 'gnome3', e); l = open(T + '/cfg/w31-mimeapps.list').read()
    check('lista de programas padrao de antes: sem espacos em volta do =', l == '[Default Applications]\ntext/plain=a.desktop\ntext/x-csrc=b.desktop;c.desktop;\n# nota = fica\n[Added Associations]\napplication/x-a+b=c.desktop\n', l)
    check('IBus herdado do GNOME nao vale aqui, outro metodo de entrada sim', fora(GTK_IM_MODULE='ibus')['GTK_IM_MODULE'] == 'gtk-im-context-simple' and fora(GTK_IM_MODULE='fcitx')['GTK_IM_MODULE'] == 'fcitx'); put('cfg/w31/env', 'W31_THEME=0\nGTK_IM_MODULE=ibus\n'); check('e a palavra final e\' do usuario', fora()['GTK_IM_MODULE'] == 'ibus'); os.remove(T + '/cfg/w31/env')
    t = open(S + 'w31-session').read(); v = t.split('vars="', 1)[1].split('"', 1)[0].split(); check('o que muda o GTK, o Qt e o xdg-open sai com a sessao, sem vazar para o GNOME', all(x in v for x in ('GTK_IM_MODULE', 'DE', 'G_RESOURCE_OVERLAYS', 'QT_STYLE_OVERRIDE')), v)
    # o GDM nao passa pelo shell de login: a sessao e' que passa. Sem isso ~/.local/bin e o ~/.bash_profile nao valeriam
    put('shells', '/bin/sh\n/bin/bash\n/bin/false\n'); put('.bash_profile', f'echo perfil >> {T}/log\nexport DO_PERFIL=sim\nPATH=$HOME/meus:$PATH\n'); e = fora(SHELL='/bin/bash', W31_SHELLS=T + '/shells')
    check('entrar passa pelo ~/.bash_profile, uma vez so', e.get('DO_PERFIL') == 'sim' and e['PATH'].startswith(T + '/meus:') and open(T + '/log').read().count('perfil') == 1, (e.get('PATH'), open(T + '/log').read())); check('e a marca disso nao sobra para os programas', 'W31_LOGIN' not in e)
    put('.bash_profile', f'echo perfil >> {T}/log\nexec bash {S}w31-session\n'); e = fora(SHELL='/bin/bash', W31_SHELLS=T + '/shells'); check('quem chama a sessao no proprio ~/.bash_profile nao entra em volta sem fim', e and open(T + '/log').read().count('perfil') == 1, open(T + '/log').read())
    os.remove(T + '/.bash_profile'); check('shell que nao deixa entrar, ou desconhecido: entra direto', all(fora(SHELL=x, W31_SHELLS=T + '/shells').get('SHELL') == x for x in ('/bin/false', '/usr/sbin/nologin', '/nao/existe')))
    p = fora()['PATH']; check('~/.local/bin entra no fim do PATH quando o perfil nao o poe, mesmo sem existir ainda', p.endswith(f':{T}/.local/bin'), p); check('e nao se repete', fora(PATH=f'{T}/.local/bin:{T}/bin:/usr/bin:/bin')['PATH'].count('.local/bin') == 1)
    # o agente de chaves SSH: no primeiro login depois de ligar, o systemd ainda nao o pos no ar
    velho = open(T + '/bin/systemctl').read(); put('bin/systemctl', f"""#!/bin/bash
printf -v l "%s|" systemctl "$@"; echo "$l" >> {T}/log
case "$*" in *show-environment*) cat {T}/amb-systemd 2>/dev/null ;; *"start gcr-ssh-agent.socket"*) [ -e {T}/sem-gcr ] && exit 5
cd {T}/run; python3 -c 'import socket; socket.socket(socket.AF_UNIX).bind("chaves")' 2>/dev/null; echo SSH_AUTH_SOCK={T}/run/chaves > {T}/amb-systemd ;; esac
""", True)
    check('agente SSH ainda fora do ar: a sessao o chama, e os programas sabem dele', fora(SSH_AUTH_SOCK='').get('SSH_AUTH_SOCK') == T + '/run/chaves', open(T + '/log').read())
    fora(SSH_AUTH_SOCK=''); check('ja no ar: so pergunta', 'gcr-ssh-agent' not in open(T + '/log').read() and fora(SSH_AUTH_SOCK='').get('SSH_AUTH_SOCK') == T + '/run/chaves')
    check('quem ja tem o seu fica com ele', fora(SSH_AUTH_SOCK='/meu/agente').get('SSH_AUTH_SOCK') == '/meu/agente'); put('amb-systemd', ''); put('sem-gcr', ''); check('sem agente nenhum: entra do mesmo jeito', not fora(SSH_AUTH_SOCK='').get('SSH_AUTH_SOCK')); put('bin/systemctl', velho, True)
    # ---- w31-shot: a foto da tela
    put('bin/grim', f'#!/bin/bash\nprintf -v l "%s|" grim "$@"; echo "$l" >> {T}/log\n[ -n "$GRIM_FALHA" ] && {{ echo "sem tela" >&2; exit 1; }}\necho foto > "${{@: -1}}"\n', True); put('bin/slurp', '#!/bin/bash\n[ -n "$SLURP" ] && echo "$SLURP" || exit 1\n', True); put('bin/xdg-user-dir', f'#!/bin/bash\necho "{T}/minhas fotos"\n', True)
    for n in ('wl-copy', 'w31ctl', 'w31-sound', 'notify-send'): put('bin/' + n, f'#!/bin/bash\nprintf -v l "%s|" {n} "$@"; echo "$l" >> {T}/log\n', True)
    F = T + '/minhas fotos/'; o, _ = run('w31-shot'); fs = os.listdir(F); check('foto: guarda, copia, pisca e toca', len(fs) == 1 and f'grim|{F}{fs[0]}|' in o and 'wl-copy|--type|image/png|' in o and 'w31ctl|flash|\n' in o and 'w31-sound|shot|' in o and 'notify' not in o, (o, fs)); check('o clarao so depois da foto', 0 <= o.find('grim') < o.find('w31ctl'), o)
    o, _ = run('w31-shot', '--area', SLURP='-10,20 300x200'); check('um pedaco: so ele pisca', 'grim|-g|-10,20 300x200|' in o and 'w31ctl|flash|-10|20|300|200|' in o, o); o, _ = run('w31-shot', '--area'); check('desistir: nada acontece', not o and len(os.listdir(F)) == 2, o); o, _ = run('w31-shot', '--area', SLURP='$(touch x) 1x1'); check('resposta estranha: nada', not o, o)
    o, r = run('w31-shot', GRIM_FALHA='1', LANG='pt_BR.UTF-8'); check('falhou: avisa, sem clarao nem arquivo vazio', 'notify-send|' in o and 'não foi salva|sem tela|' in o and 'w31ctl' not in o and 'w31-sound|exclamation|' in o and r.returncode == 1 and len(os.listdir(F)) == 2, (o, os.listdir(F)))
    for n in ('w31ctl', 'w31-sound', 'grim', 'slurp', 'notify-send', 'wl-copy', 'xdg-user-dir'): os.remove(T + '/bin/' + n)
    # ---- w31-session: o river cai de repente e nada pode ficar tentando de novo (iria se ligar a sessao seguinte)
    for n, t in (('w31-wm', .4), ('w31-bar', .4), ('w31-progman', .4)): put('bin/' + n, f'#!/bin/bash\necho {n} >> {T}/log\nsleep {t}\nexit 1\n', True)
    for n in ('dbus-update-activation-environment', 'w31-idle', 'w31-sound'): put('bin/' + n, '#!/bin/bash\n', True)
    put('bin/river', '#!/bin/bash\nsh -c "$2" &\nwait\n', True); lines = lambda: open(T + '/log').read().split() if os.path.exists(T + '/log') else []
    if os.path.exists(T + '/log'): os.remove(T + '/log')
    env = {'HOME': T, 'XDG_CONFIG_HOME': T + '/cfg', 'XDG_RUNTIME_DIR': T + '/run', 'PATH': T + '/bin:/usr/bin:/bin', 'W31_SHARE': os.environ['W31_DATA'], 'W31_SESSION_PID': '1'}
    q = subprocess.Popen([T + '/bin/river', '-c', f'bash {S}w31-session inner'], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True); time.sleep(1.6); l = lines()
    check('WM, barra e Gerenciador de Programas voltam se cairem', l.count('w31-wm') >= 2 and l.count('w31-bar') >= 2 and l.count('w31-progman') >= 2, l)
    q.kill(); q.wait(); time.sleep(1.6); l = len(lines()); time.sleep(2.2); check('sem o river, ninguem tenta de novo', len(lines()) == l, lines()); left = subprocess.run(['pgrep', '-s', str(q.pid)], capture_output=True, text=True).stdout; check('e nada sobra rodando', not left, left)
    # ---- w31-sound
    D = os.environ['W31_DATA'] + '/sounds/'
    evs = [l.split('=')[0].strip() for l in open(os.environ['W31_DATA'] + '/sounds.ini') if '=' in l and l[0] not in '#;']
    for e in evs: o, _ = run('w31-sound', e); check('som de ' + e, o.startswith('pw-play|' + D), o)
    conf('sounds.ini', 'enabled = 1\n[events]\nstart = none\nstop = /nao/existe.wav\nnotify = bell.wav\n'); check('nenhum', not run('w31-sound', 'start')[0]); check('arquivo que sumiu: silencio', not run('w31-sound', 'stop')[0]); o, _ = run('w31-sound', 'notify'); check('trocado', o == f'pw-play|{D}bell.wav|\n', o)
    p = put('a b$(touch x).wav', 'RIFF'); conf('sounds.ini', f'[events]\nnotify = {p}\n'); o, _ = run('w31-sound', 'notify'); check('caminho esquisito', o == f'pw-play|{p}|\n', o)
    conf('sounds.ini', 'enabled = 0\n'); check('desligados', not run('w31-sound', 'question')[0]); o, _ = run('w31-sound', '--file', 'bell.wav'); check('Testar toca mesmo desligado', 'bell.wav' in o, o); check('evento desconhecido', not run('w31-sound', 'nada')[0])
    os.remove(T + '/cfg/w31/sounds.ini'); put('bin/pw-play', f'#!/bin/bash\necho x >> {T}/log; sleep 1\n', True); env = {**os.environ, 'HOME': T, 'XDG_CONFIG_HOME': T + '/cfg', 'XDG_RUNTIME_DIR': T + '/run', 'PATH': T + '/bin:/usr/bin:/bin', 'W31_SHARE': os.environ['W31_DATA']}; open(T + '/log', 'w').close()
    ps = [subprocess.Popen(['bash', S + 'w31-sound', 'notify'], env=env) for _ in range(6)]; [q.wait() for q in ps]; o = open(T + '/log').read(); check('rajada de avisos toca uma vez so', o == 'x\n', repr(o))
finally:
    if '/w31-teste-' in T: shutil.rmtree(T, ignore_errors=True)
print(f'{fails} falha(s)'); sys.exit(fails > 0)
