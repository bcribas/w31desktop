"""As pecas combinam entre si: icones, sons, textos, atalhos e arquivos instalados. Pega o esquecimento tipico de quem acrescenta algo."""
import os, re, subprocess, sys, wave
import xml.dom.minidom as X
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); fails = 0
def check(n, ok, info=''):
    global fails; fails += not ok; print(('ok    ' if ok else 'FALHOU'), n, '' if ok else info, flush=True)
def rd(p): return open(os.path.join(R, p), encoding='utf-8').read()
src = {os.path.relpath(os.path.join(d, f), R): None for d, _, fs in os.walk(R + '/src') for f in fs if f.endswith(('.c', '.h'))}
for p in src: src[p] = rd(p)
meson = rd('meson.build'); icons = {f[:-4] for f in os.listdir(R + '/data/icons/w31')} | {'w31-progman'}; todo = '\n'.join(src.values())
# icones
usados = set(re.findall(r'icon_own\("([^"]+)"', todo)); check('todo icone usado existe', usados <= icons, usados - icons)
ap = re.findall(r'\{\s*"([a-z]+)",\s*"[^"]*",\s*"[^"]*"', re.search(r'applets\[\]\s*=\s*\{(.*?)\n\};', src['src/control/main.c'], re.S)[1]); check('achou os assuntos do Painel', len(ap) > 15, ap); check('todo assunto do Painel tem icone', set(ap) <= icons, set(ap) - icons)
bad = []
for f in os.listdir(R + '/data/icons/w31'):
    try: X.parse(f'{R}/data/icons/w31/{f}')
    except Exception as e: bad.append((f, e))
check('todo icone e SVG valido', not bad, bad)
# sons
evs = dict(re.findall(r'^([\w-]+)\s*=\s*(\S+)', rd('data/sounds.ini'), re.M)); fora = {v for v in evs.values() if not os.path.exists(f'{R}/data/sounds/{v}')}; check('todo som de fabrica existe', not fora, fora)
toc = set(re.findall(r'(?:snd_play|beep_)\("([^"]+)"', todo)) | {'start', 'notify'} | {m for f in os.listdir(R + '/session') for m in re.findall(r'^\s*w31-sound (\w+)', rd('session/' + f), re.M)}; check('todo evento tocado tem som', toc <= set(evs), toc - set(evs))
pain = set(re.findall(r'\{\s*"([a-z-]+)",', re.search(r'evs\[\]\s*=\s*\{(.*?)\};', src['src/control/sounds.c'], re.S)[1])); check('o Painel mostra os mesmos eventos', pain == set(evs), pain ^ set(evs))
bad = []
for f in os.listdir(R + '/data/sounds'):
    with wave.open(f'{R}/data/sounds/{f}') as w: s = w.getnframes() / w.getframerate(); (0.03 < s < 5) or bad.append((f, s))
check('sons curtos e legiveis', not bad, bad)
# protetores: os nomes gravados sao os mesmos em toda parte
seg = set(re.findall(r'"([a-z]+\.ini)"', re.search(r'conf_again\(.*?all\[\] = \{(.*?)\};', src['src/common/ui.c'], re.S)[1])); quer = set(re.findall(r'strcmp\((?:f|name|file), "([a-z]+\.ini)"', todo)); check('pasta de configuracao trocada: todo arquivo que alguem segue e relido', quer and quer <= seg, quer - seg)
kinds = re.findall(r'"(\w+)"', re.search(r'saver_kinds\[[^\]]*\]\s*=\s*\{(.*?)\}', src['src/saver/anim.c'], re.S)[1]); check('o Painel conhece todos os protetores', len(kinds) == 5 and all(f'"{k}"' in src['src/control/saver.c'] or k in ('none', 'blank') for k in kinds), kinds)
# programas
for f in sorted(f for f in os.listdir(R + '/data') if f.endswith('.desktop')):
    t = rd('data/' + f); ex = re.search(r'^Exec=(\S+)', t, re.M)[1]; ic = re.search(r'^Icon=(\S+)', t, re.M)[1]; check(f'{f}: programa, icone, portugues, instalado', f"executable('{ex}'" in meson and ic in icons and 'Name[pt_BR]=' in t and f"'data/{f}'" in meson and f'{ic}.svg' in meson, (ex, ic))
for f in os.listdir(R + '/session'):
    if rd('session/' + f).startswith('#!'): check(f'{f} instalado', f"'session/{f}'" in meson)
falta = [p for p in src if p.endswith('.c') and f"'{p}'" not in meson]; check('todo .c e compilado', not falta, falta)
a = re.search(r'dflt\[\] = \{ (.*?) \};', src['src/control/power.c'])[1]; b = re.search(r'declare -A v=\((.*?)\)\n', rd('session/w31-idle'))[1]
check('a Energia mostra os tempos que valem de fabrica', a == 'idle, idle ? idle + 5 : 0, 0, 0' and b == '[lock]=$idle [screen-off]=$((idle ? idle + 5 : 0)) [suspend-ac]=0 [suspend-battery]=0 [lock-on-suspend]=1', (a, b))
# atalhos: toda acao de fabrica existe no window manager e no Painel
acts = {a.split()[0] for a in re.findall(r'\{\s*"[^"]+",\s*"([^"]+)"\s*\}', src['src/common/keys.c'])}; wm = src['src/wm/input.c'] + src['src/wm/ipc.c']; nao = {a for a in acts if f'"{a}"' not in wm}; check('todo atalho de fabrica faz alguma coisa', len(acts) > 15 and not nao, nao)
prog = set(re.findall(r'"exec (w31-[a-z]+)', src['src/common/keys.c'])); check('e todo programa nosso chamado por eles e instalado', prog and all(f"'session/{x}'" in meson or f"executable('{x}'" in meson for x in prog), prog)
nomes = set(re.findall(r'\{ K_[A-Z]+, "([^"]+)"', src['src/control/shortcuts.c'])); fab = {a for a in re.findall(r'\{\s*"[^"]+",\s*"([^"]+)"\s*\}', src['src/common/keys.c'].split('key_ndefaults')[0])}; sem = {a for a in fab if a not in nomes and not re.match(r'(desktop|send) \d+$', a)}; check('todo atalho de fabrica tem nome no Painel', len(nomes) > 40 and not sem, sem)
# textos: os dois idiomas com os mesmos %, e uma so letra sublinhada
bad = []
for p, t in src.items():
    for m in re.finditer(r'\b_\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+),\s*((?:"(?:[^"\\]|\\.)*"\s*)+)\)', t):
        a, b = (''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', x)) for x in m.groups()); fa, fb = (re.findall(r'%[-0-9.]*[a-zA-Z%]', x) for x in (a, b))
        if fa != fb or (a and not b) or any(len(re.findall(r'(?<!&)&(?!&)\w', x)) > 1 for x in (a, b)): bad.append((p, a, b))
check('textos nos dois idiomas combinam', not bad, bad)
# wm.ini de exemplo: toda chave que ele mostra existe, e toda acao tambem
ex = rd('data/wm.ini'); wmc = '\n'.join(t for p, t in src.items() if p.startswith('src/wm/')); ks = set(re.findall(r'^# ?([a-z][a-z-]+) = ', ex, re.M)); nao = {k for k in ks if f'"{k}"' not in wmc and not (re.match('mouse-|touchpad-', k) and f'"-{k.split("-", 1)[1]}"' in src['src/wm/devices.c'])}; check('chaves do wm.ini de exemplo', len(ks) > 15 and not nao, nao)
q = ex[ex.index('# Acoes:'):]; ac = set(re.findall(r'(?:^#   |  +)([a-z][a-z-]+)', q, re.M)); check('acoes do wm.ini de exemplo', len(ac) > 20 and all(f'"{k}"' in wmc for k in ac), {k for k in ac if f'"{k}"' not in wmc})
pos = re.search(r'tile (\S+)', q[q.index('undo'):])[1].split('|'); check('posicoes de encostar documentadas', len(pos) == 8 and all(f'"{k}"' in wmc for k in pos), pos)
# acesso ao touchpad: so a ele, so para quem esta no computador, e antes da regra do systemd que da o acesso (73)
r = [l for l in rd('session/70-w31-touchpad.rules').splitlines() if l and l[0] != '#']; check('a regra udev abre so o touchpad', len(r) == 1 and 'ENV{ID_INPUT_TOUCHPAD}=="1"' in r[0] and 'ENV{ID_INPUT_KEYBOARD}!="1"' in r[0] and 'TAG+="uaccess"' in r[0] and 'MODE' not in r[0] and 'GROUP' not in r[0], r); check('e e instalada', '70-w31-touchpad.rules' in meson and (not os.path.exists(R + '/packaging/w31.spec') or '70-w31-touchpad.rules' in rd('packaging/w31.spec'))) # ao gerar o pacote o .spec nao vem junto
# o que programas de fora usam (o jogo Prumo, por exemplo): mudar isto quebra os outros; se for de proposito, avise e mude aqui
cores = "desktop workspace window window-text menu menu-text title title-text inactive-title inactive-title-text border inactive-border frame scrollbar button-face button-shadow button-light button-text gray-text highlight highlight-text".split()
got = re.findall(r'"([a-z-]+)"', re.search(r'scol_key\[S_COUNT\]\s*=\s*\{(.*?)\};', src['src/common/draw.c'], re.S)[1]); check('nomes das cores em colors.ini sao os de sempre', got == cores and '"colors"' in src['src/common/draw.c'], set(got) ^ set(cores))
check('a sessao se apresenta como w31', re.search(r'XDG_CURRENT_DESKTOP=w31(:|\s)', rd('session/w31-session')))
check('a moldura e do window manager', 'river_window_v1_use_ssd(' in src['src/wm/window.c'])
check('Categories=Game cai no grupo Jogos', re.search(r'HAS\("Game"\)\) return _\("Games", "Jogos"\)', src['src/progman/progman.c']))
# a documentacao nas duas linguas: as mesmas secoes, tabelas, comandos e teclas, e nenhum link para o que nao existe
pares = [p for p in (('README', ''), ('HISTORY', ''), ('testing', 'docs/'), ('proposal', 'docs/')) if os.path.exists(f'{R}/{p[1]}{p[0]}.md')]
def forma(t): # o que tem de ser igual, seja qual for a lingua
    cod = re.findall(r'^```.*?^```', t, re.M | re.S); fora = re.sub(r'^```.*?^```', '', t, flags=re.M | re.S)
    return {'secoes': re.findall(r'^#+', fora, re.M), 'linhas de tabela': len(re.findall(r'^\|', fora, re.M)), 'itens': len(re.findall(r'^- ', fora, re.M)),
            'comandos': [re.sub(r'\s+#.*|NOVO|NEW|ANTIGO|OLD|(?<=tests/tela.py )\w+', '', l).rstrip() for c in cod if c.startswith('```sh') for l in c.splitlines()],
            'arquivos': sorted(set(re.findall(r'`(~?[\w./-]+\.(?:sh|py|ini|c|h|spec|patch|list|rules|qcow2)|~/[\w./-]+|[A-Z][A-Z0-9_]+=\S*?)`', fora)))}
for n, d in pares:
    en, pt = rd(f'{d}{n}.md'), rd(f'{d}{n}.pt-BR.md'); a, b = forma(en), forma(pt); dif = {k: (a[k], b[k]) if not isinstance(a[k], list) else [x for x in a[k] + b[k] if a[k].count(x) != b[k].count(x)] for k in a if a[k] != b[k]}
    check(f'{d}{n}: ingles e portugues dizem o mesmo', not dif, dif); check(f'{d}{n}: cada lingua aponta para a outra', f'({n}.pt-BR.md)' in en and f'({n}.md)' in pt)
    if os.path.exists(R + '/docs/testing.md'): # no pacote so vai o README
        for f, t in ((f'{d}{n}.md', en), (f'{d}{n}.pt-BR.md', pt)): maus = [l for l in re.findall(r'\]\((?!https?:)([^)#]+)', t) if not os.path.exists(os.path.join(R, d, l))]; check(f'{f}: todo link existe', not maus, maus)
if os.path.exists(R + '/tests/run.sh') and os.path.exists(R + '/docs/testing.md'):
    suites = set(re.search(r'suites=\(\$\{@:-([^}]*)', rd('tests/run.sh'))[1].split()) | {'net1', 'fm3'}; tem = {f[:-3] for f in os.listdir(R + '/tests') if re.match(r'[a-z]+\d+\.py$', f)}
    check('toda suite esta em tests/run.sh', suites == tem, suites ^ tem)
    for f in ('docs/testing.md', 'docs/testing.pt-BR.md'): dito = set(re.findall(r'`([a-z]+\d+)`', ''.join(l for l in rd(f).splitlines(True) if l.startswith('| `')))); check(f'{f}: fala de toda suite', suites <= dito, suites - dito)
if os.path.exists(R + '/docs/foot.ini'): # a recomendacao para o foot; nao vai no pacote
    t = rd('docs/foot.ini'); check('docs/foot.ini: 16 cores nos dois temas, moldura nossa, sem piscar', len(re.findall(r'^(?:regular|bright)[0-7]=[0-9a-f]{6}$', t, re.M)) == 32 and 'preferred=server' in t and '\nblink=no' in t and all('foot.ini' in rd(x) for x in ('README.md', 'README.pt-BR.md')) and 'foot.ini' not in meson)
# nada da Microsoft, nada pessoal
bad = [f for d, _, fs in os.walk(R + '/data') for f in fs if f.lower().endswith(('.exe', '.dll', '.ico', '.cpl', '.icl'))]; check('nenhum arquivo de Windows no projeto', not bad, bad)
print(f'{fails} falha(s)'); sys.exit(fails > 0)
