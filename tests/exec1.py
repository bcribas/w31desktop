# Executar e Gerenciador de Programas: acham o que esta em ~/.local/share/applications (inclusive em subpastas, e com o programa em ~/.local/bin)
# limite: 200 segundos
import sys; sys.argv[0] = 'pm-exec1.py' # enxerga o Gerenciador de Programas
from lib import *
LOC = '~/.local/share/applications'
def desk(f, name, ex, mais=''):
    ex = ex.replace('%', '%%'); sh(f"mkdir -p $(dirname {LOC}/{f}); printf '[Desktop Entry]\\nType=Application\\nName={name}\\nExec={ex}\\n{mais}' > {LOC}/{f}")
def run(t, *k): # Super+Espaco, escreve, Enter; devolve o titulo da janela que abriu
    a = {w.id for w in st().all}; key('meta_l-spc'); until(lambda: named('Run'), 5); time.sleep(.4); typ(t); time.sleep(.5)
    shot('executar-' + t.replace(' ', '-').replace('/', '')); key(*(k or ('ret',))); s = wait(lambda s: any(w.id not in a and w.title not in ('Run', '') for w in s.all) and not named('Run', s), 5); return next((w.title for w in s.all if w.id not in a and w.title != 'Run'), None)
def shut(): sh('killapps'); time.sleep(.3)
backup(); sh(f'''killapps; w31ctl desktop 1; [ -e ~/apps.w31 ] || mv {LOC} ~/apps.w31 2>/dev/null; rm -rf {LOC}; mkdir -p ~/.local/bin; cat > ~/.local/bin/zebraloc <<'FIM'
#!/bin/sh
exec foot -T "local $*"
FIM
chmod +x ~/.local/bin/zebraloc; pkill -x w31-progman; sleep 2.5'''); wait(lambda s: s['w31-progman'])
try:
    check('~/.local/bin esta no PATH da sessao', '/.local/bin' in sh("tr '\\0' '\\n' < /proc/$(pgrep -xo w31-wm)/environ | grep ^PATH="), sh("tr '\\0' '\\n' < /proc/$(pgrep -xo w31-wm)/environ | grep ^PATH="))
    # a pasta nem existia quando o Gerenciador de Programas abriu
    desk('zebra1.desktop', 'Zebra Simples', 'foot -T simples'); check('instalado com tudo aberto: aparece no Gerenciador, mesmo que a pasta nao existisse', until(lambda: 'zebra1' in cfg('progman.ini'), 6), cfg('progman.ini')[-300:])
    desk('zebra2.desktop', 'Listrada Local', 'zebraloc %U', 'TryExec=zebraloc\nKeywords=quagga;okapi;\nGenericName=Bicho Listrado\n'); desk('sub/zebra3.desktop', 'Zebra Funda', 'foot -T funda'); desk('zebra4.desktop', 'Zebra Terminal', 'sh -c "echo oi; sleep 60"', 'Terminal=true\n'); desk('zebra5.desktop', 'Zebra Quebrada', 'nada', 'TryExec=nao-existe-mesmo\n')
    check('os de ~/.local/bin e os de subpasta tambem', until(lambda: all(x in cfg('progman.ini') for x in ('zebra2', 'sub-zebra3', 'zebra4')), 7) and 'zebra5' not in cfg('progman.ini'), cfg('progman.ini')[-400:])
    check('Executar: pelo nome', (r := run('zebra simples')) == 'simples', r); shut()
    check('programa de ~/.local/bin', (r := run('listrada')) in ('local', 'local '), r); shut()
    check('em subpasta', (r := run('zebra funda')) == 'funda', r); shut()
    check('pelo comando', (r := run('zebraloc')) in ('local', 'local '), r); shut()
    check('por uma palavra-chave', (r := run('quagga')) in ('local', 'local '), r); shut()
    check('pela descricao', (r := run('bicho')) in ('local', 'local '), r); shut()
    check('comando comum continua valendo', (r := run('foot -T comum')) == 'comum', r); shut()
    a = run('foot'); check('nome exato de um programa instalado', a, a); shut()
    # o que roda num terminal usa o escolhido no Painel
    ini('terminal', 'foot'); time.sleep(.5); r = run('zebra terminal'); s = st(); check('programa de terminal: abre no terminal escolhido', any(w.app == 'foot' for w in s.wins), s); shut(); sh('rm -f ~/.config/w31/wm.ini; w31ctl reload')
    # tirar
    sh(f'rm -r {LOC}/sub {LOC}/zebra1.desktop'); itens = lambda: ' '.join(l for l in cfg('progman.ini').splitlines() if l.startswith('item')); check('desinstalados: saem do Gerenciador', until(lambda: 'zebra2' in itens() and 'zebra1' not in itens() and 'zebra3' not in itens(), 7), [x for x in itens().split(' item = ') if 'zebra' in x])
    check('e sao esquecidos', 'zebra1' not in cfg('progman.ini'), cfg('progman.ini')[-300:]); desk('zebra1.desktop', 'Zebra Simples', 'foot -T simples'); check('instalado de novo: volta', until(lambda: 'zebra1' in itens(), 7), itens()[-200:])
    sh(f'mv {LOC}/zebra4.desktop ~/z4; sleep .4; mv ~/z4 {LOC}/zebra4.desktop; sleep 2.5'); check('atualizar um programa (some e volta num instante) nao mexe nele', itens().count('zebra4') == 1)
    # arquivos que nao interessam nao acordam ninguem
    q = lambda: int(sh("awk '/nonvoluntary/{n+=$2} /^voluntary/{n+=$2} END{print n}' /proc/$(pgrep -xo w31-progman)/status")); move(1500, 900); time.sleep(3); a = q(); sh('for i in $(seq 30); do echo x > ~/.local/share/recente.$i; rm ~/.local/share/recente.$i; done; sleep 2.5'); b = q(); check('outros arquivos em ~/.local/share nao fazem reler tudo', b - a < 12, b - a)
finally: sh(f'killapps; rm -rf {LOC}; [ -e ~/apps.w31 ] && mv ~/apps.w31 {LOC} || mkdir -p {LOC}; rm -f ~/.local/bin/zebraloc'); restore(); sh('pkill -x w31-progman'); time.sleep(1.5)
finish()
