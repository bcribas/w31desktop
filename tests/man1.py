# O que os manuais prometem a quem usa a linha de comando: codigos de saida, formato do w31ctl, e as paginas lidas pelo proprio man
from lib import *
def rc(c): return int(sh(c + ' >/dev/null 2>&1 </dev/null; echo $?').split()[-1])
def rcs(n, d): r = {c: rc(c) for c in d}; check(n, r == d, {c: (v, d[c]) for c, v in r.items() if v != d[c]})
backup()
try:
    sh('killapps; w31ctl desktop 1; printf "zoom = 1\\n[input]\\nxkb-layout = us,br\\n" > ~/.config/w31/wm.ini; w31ctl reload; app um foot -T um; waitwin 1; sleep .5')
    # as paginas, como uma pessoa as le
    v = sh('for p in w31 w31-wm w31ctl w31.ini w31-wm.ini; do MANWIDTH=80 LC_ALL=C.UTF-8 man $p 2>&1 | head -4 | tr "\\n" " "; echo; done').splitlines(); check('man acha as paginas', len(v) == 5 and all('NAME' in l and 'w31 Manual' in l for l in v), v)
    v = sh('for p in w31 w31ctl w31-wm.ini; do MANWIDTH=80 man -M /usr/share/man/pt $p 2>&1; done'); check('e em portugues, com os acentos', v.count('Manual do w31') >= 3 and 'AÇÕES' in v and 'CÓDIGO DE SAÍDA' in v and 'CONFIGURAÇÃO' not in v and '\ufffd' not in v, v[:300])
    v = sh('man -w w31-wm; man -w 5 w31.ini; man -w 7 w31').split(); check('cada uma na sua secao', len(v) == 3 and all(f'/man{s}/' in l for s, l in zip('157', v)), v)
    # codigos de saida
    rcs('opcao desconhecida: 2', {'w31-progman --nada': 2, 'w31-fileman --nada': 2, 'w31-saver --nada': 2, 'w31-control nada': 2, 'w31ctl': 2})
    rcs('sem servidor Wayland: 1', {f'env -u WAYLAND_DISPLAY -u DISPLAY XDG_RUNTIME_DIR=/run/user/1000/nada timeout 5 {p}': 1 for p in ('w31-wm', 'w31-progman', 'w31-fileman', 'w31-control', 'w31-mines', 'w31-share', 'w31-bar', 'w31-saver --test')})
    check('ja ha um gerenciador de janelas: 1', rc('timeout 20 w31-wm') == 1 and st().wins); rcs('w31ctl: 0 aceito, 1 desconhecido ou sem janela', {'w31ctl list': 0, 'w31ctl none': 0, 'w31ctl nada': 1, 'w31ctl win-focus nada': 1, 'env XDG_RUNTIME_DIR=/nada w31ctl list': 1})
    rcs('protetor, som, tampa e tela', {'w31-saver --stop': 1, 'w31-saver --lock': 1, 'w31-sound --file /nada.wav': 1, 'w31-sound --file none': 0, 'w31-lock --wake': 0, 'w31-control --displays': 0, 'w31-idle --suspend nada': 0}); check('w31-theme escreve onde ficou', sh('w31-theme').strip() == '/run/user/1000/w31-theme')
    # o formato do w31ctl list
    key('shift'); i = sh('idof foot').strip(); v = sh('w31ctl list').splitlines(); f = {'desk': r'desk 1 \d+', 'zoom': r'zoom 1 [\d.]+', 'layout': r'layout 1 2 us \S.*', 'bar': r'bar -?\d+ -?\d+ \d+ \d+', 'win': r'win \S+ \d+ [fmMFtd]*\. -?\d+ -?\d+ \d+ \d+ \S+\t.*', 'end': 'end'}
    check('w31ctl list: cada linha como no manual', v[-1] == 'end' and {l.split()[0] for l in v} == set(f) and all(re.fullmatch(f[l.split()[0]], l) for l in v), v)
    marca = lambda: (w := next(w for w in st().wins if w.id == i)) and (w.desk, w.fl)
    def faz(*cs): sh('; '.join(f'w31ctl {c}' for c in cs) + '; sleep .5'); return marca()
    r = {'ativa': faz(f'win-focus {i}'), 'maximizada': faz(f'win-maximize {i}'), 'restaurada': faz(f'win-restore {i}'), 'tela cheia': faz('fullscreen'), 'de volta': faz('fullscreen'), 'metade': faz('tile left'), 'inteira': faz('restore'), 'minimizada': faz(f'win-minimize {i}'), 'do icone': faz(f'win-restore {i}'), 'em todos': faz('all-desktops'), 'so aqui': faz('all-desktops'), 'mandada': faz(f'win-send {i} 2')}
    q = {'ativa': (1, 'f.'), 'maximizada': (1, 'fM.'), 'restaurada': (1, 'f.'), 'tela cheia': (1, 'fF.'), 'de volta': (1, 'f.'), 'metade': (1, 'ft.'), 'inteira': (1, 'f.'), 'minimizada': (1, 'm.'), 'do icone': (1, 'f.'), 'em todos': (0, 'f.'), 'so aqui': (1, 'f.'), 'mandada': (2, '.')}
    check('as marcas e os desktops de uma janela', r == q, {k: (r[k], q[k]) for k in q if r[k] != q[k]}); check('mandar a janela nao leva junto', st().cur == 1, st())
    sh(f'w31ctl win-send {i} 1; w31ctl win-at {i} 200 300 640 400; sleep .5'); w = st()['foot']; check('win-at: lugar e tamanho', (w.x, w.y) == (200, 300) and abs(w.w - 640) < 20 and abs(w.h - 400) < 30, w)
    v = sh('timeout 3 w31ctl subscribe > ~/sub.txt & sleep .6; w31ctl desktop 2 >/dev/null; sleep .4; w31ctl power >/dev/null; sleep .4; w31ctl desktop 1 >/dev/null; wait; cat ~/sub.txt; rm ~/sub.txt').splitlines(); check('subscribe repete a lista e conta do botao de ligar', v.count('end') >= 3 and 'desk 2' in ' '.join(l[:6] for l in v) and 'power 0' in v, v[:30])
    key('esc'); sh('app inib w31ctl inhibit; sleep .6'); key('meta_l-pgdn'); time.sleep(.5); a = st().cur; sh('systemctl --user stop app-inib; sleep .5'); key('meta_l-pgdn'); b = wait(lambda s: s.cur == 2).cur; check('inhibit desliga os atalhos so enquanto roda', (a, b) == (1, 2), (a, b))
    # os exemplos de w31.ini(5) e w31-wm.ini(5) funcionam como estao escritos
    ex = lambda p: re.sub(r'\\-', '-', re.search(r'\.EX\n(.*?)\n\.EE', open(ROOT + '/man/' + p, encoding='utf-8').read(), re.S)[1])
    sh(f"w31ctl desktop 1; cat > ~/.config/w31/wm.ini <<'E'\nzoom = 1\n{ex('w31-wm.ini.5')}\nE\n: > ~/w31.log; w31ctl reload; sleep .8"); v = sh('grep -a "wm.ini\\|atalho invalido" ~/w31.log'); l = [x for x in sh('w31ctl list').splitlines() if x.startswith('layout')]; check('o exemplo do wm.ini vale, sem reclamacao', not v and l and l[0].startswith('layout 1 2 br '), (v, l))
    sh('w31ctl desktop 2; w31ctl desktop 1; sleep .3'); key('meta_l-grave_accent'); time.sleep(.5); check('e a acao none desliga um atalho de fabrica', st().cur == 1, st())
finally: sh('systemctl --user stop app-inib; killapps; w31ctl desktop 1'); restore(); sh('w31ctl reload; sleep .5')
finish()
