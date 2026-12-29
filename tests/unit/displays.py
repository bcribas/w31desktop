"""Monitores: o que "w31-control --displays" pede ao wlr-randr (um de mentira no PATH) para cada displays.ini."""
import json, os, shutil, subprocess, sys, tempfile
control = sys.argv[1]; fails = 0
T = tempfile.mkdtemp(prefix='w31-teste-', dir=os.environ.get('TMPDIR', '/var/tmp'))
def check(n, ok, info=''):
    global fails; fails += not ok; print(('ok    ' if ok else 'FALHOU'), n, '' if ok else info, flush=True)
def put(n, d, x=False):
    p = os.path.join(T, n); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'w').write(d); os.chmod(p, 0o755 if x else 0o644)
def tela(*modos, atual=0): # um monitor com esses modos, no de numero "atual"
    put('saidas', json.dumps([{'name': 'HDMI-A-2', 'make': 'Fabrica', 'model': 'Largo', 'serial': '1', 'enabled': True, 'position': {'x': 0, 'y': 0}, 'scale': 1.0, 'transform': 'normal',
        'modes': [{'width': w, 'height': h, 'refresh': hz, 'preferred': not i, 'current': i == atual} for i, (w, h, hz) in enumerate(modos)]}]))
def pede(modo, **e): # com esse modo guardado, o que foi pedido (vazio: nada a mudar) e o que saiu de erro
    put('cfg/w31/displays.ini', f'[Fabrica Largo 1]\non = 1\nmode = {modo}\npos = 0,0\nscale = 1\ntransform = normal\n')
    for f in ('log', 'vez'):
        if os.path.exists(f'{T}/{f}'): os.remove(f'{T}/{f}')
    env = {**os.environ, 'HOME': T, 'XDG_CONFIG_HOME': T + '/cfg', 'XDG_RUNTIME_DIR': T, 'PATH': T + '/bin:/usr/bin:/bin', **e}
    r = subprocess.run([control, '--displays'], env=env, capture_output=True, text=True, timeout=30)
    return (open(T + '/log').read().split('\n')[0] if os.path.exists(T + '/log') else ''), r.stderr.strip()
try:
    put('bin/wlr-randr', f'#!/bin/bash\n[ "$1" = --json ] && exec cat {T}/saidas\necho "$* " >> {T}/log\n', True)
    # a mesma resolucao em varias frequencias, com a preferida primeiro: sem o "@", o wlr-randr fica com ela
    largo = [(3440, 1440, 59.973), (3840, 2160, 60.0), (3440, 1440, 99.982), (1920, 1080, 119.88), (1920, 1080, 60.0)]
    tela(*largo); o, err = pede('3440x1440@99.982'); check('a frequencia escolhida vai no pedido', ' --mode 3440x1440@99.982 ' in o, (o, err)); check('sem aviso de erro das bibliotecas', not err, err)
    o, _ = pede('1920x1080@60.000'); check('outra resolucao, com a frequencia dela', ' --mode 1920x1080@60.000 ' in o, o)
    o, _ = pede('3440x1440@99.982', LANG='pt_BR.UTF-8', LC_ALL='pt_BR.UTF-8'); check('em portugues, com ponto e nao virgula', ' --mode 3440x1440@99.982 ' in o, o)
    o, _ = pede('3440x1440@100'); check('sem uma igual, a mais proxima', ' --mode 3440x1440@99.982 ' in o, o)
    tela(*largo, atual=2); o, _ = pede('3440x1440@99.982'); check('ja esta nela: nada a pedir', not o, o)
    tela(*largo, atual=2); o, _ = pede('3440x1440@59.973'); check('e volta para a mais lenta', ' --mode 3440x1440@59.973 ' in o, o)
    tela((1280, 720, 0.0), (1600, 1000, 0.0)); o, err = pede('1600x1000@0.000'); check('tela virtual, sem frequencia: so o tamanho', ' --mode 1600x1000 ' in o and not err, (o, err))
    # um monitor acordando: nas primeiras perguntas ainda nao ha nenhum, ou ele recusa os primeiros pedidos
    tela(*largo); vez = f'n=$(cat {T}/vez 2>/dev/null || echo 0); echo $((n + 1)) > {T}/vez\n'
    put('bin/wlr-randr', f'#!/bin/bash\n[ "$1" = --json ] && {{ {vez}[ $n -lt 2 ] && echo "[]" || cat {T}/saidas; exit; }}\necho "$* " >> {T}/log\n', True)
    o, _ = pede('3440x1440@99.982'); check('nenhum monitor ainda: pergunta de novo', ' --mode 3440x1440@99.982 ' in o, o)
    put('bin/wlr-randr', f'#!/bin/bash\n[ "$1" = --json ] && exec cat {T}/saidas\n{vez}[ $n -lt 5 ] && exit 1\necho "$* " >> {T}/log\n', True)
    o, _ = pede('3440x1440@99.982'); check('recusou: insiste', ' --mode 3440x1440@99.982 ' in o, o)
finally: shutil.rmtree(T)
print(f'{fails} falha(s)'); sys.exit(fails > 0)
