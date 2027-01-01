"""Os manuais (man/, e man/pt em portugues) dizem o que os programas fazem: toda opcao, acao, atalho, chave de configuracao e variavel
que existe no codigo esta escrita, nada do que esta escrito deixou de existir, e as duas linguas dizem o mesmo."""
import os, re, shutil, subprocess, sys
from collections import Counter
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); fails = 0
def check(n, ok, info=''):
    global fails; fails += not ok; print(('ok    ' if ok else 'FALHOU'), n, '' if ok else info, flush=True)
def rd(p): return open(os.path.join(R, p), encoding='utf-8').read()
def same(n, doc, code): check(n, code and doc == code, {'falta no manual': sorted(code - doc), 'nao existe no codigo': sorted(doc - code)})

# ---- o bastante de roff para ler as nossas paginas
ESC = {r'\-': '-', r'\(ti': '~', r'\(ha': '^', r'\(mu': '×', r'\(lq': '“', r'\(rq': '”', r'\&': ''}
def plain(s): return re.sub(r'\\\(..|\\[-&]', lambda m: ESC[m[0]], s)
def pieces(l): # uma linha -> [(fonte, texto)]
    m = re.match(r'\.(BR|RB|BI|IB|IR|RI|B|I) (.*)', l)
    if m: a = [x.replace('\0', '"') for x in (q if q else w for q, w in re.findall(r'"([^"]*)"|([^\s"]+)', m[2].replace('"""', '"\0')))]; runs = [(m[1][i % len(m[1])], x) for i, x in enumerate([' '.join(a)] if len(m[1]) == 1 else a)]
    elif l.startswith('.'): return []
    else: runs = [('R', l)]
    out = []
    for f, x in runs:
        antes = f # \fP volta a fonte anterior
        for i, y in enumerate(re.split(r'\\f([BIRP])', x)):
            if i % 2: f, antes = antes if y == 'P' else y, f
            elif y: out.append([f, plain(y)]) if not out or out[-1][0] != f else out.__setitem__(-1, [f, out[-1][1] + plain(y)])
    return out
class Page:
    def __init__(s, p):
        s.raw = rd(p); s.lines = s.raw.split('\n'); s.sh = []; s.shape = []; s.heads = []; s.bold = Counter(); s.paths = Counter(); s.refs = []; s.body = {}
        sh = ss = ''; tp = False; s.loose = []; ex = False
        for l in s.lines:
            if l in ('.EX', '.EE'): ex = l == '.EX'; continue
            if ex: s.bold[l] += 1; continue
            if l.startswith('.SH '): sh = l[4:]; ss = ''; s.sh.append(sh); s.shape.append('SH'); continue
            if l.startswith('.SS '): ss = l[4:]; s.shape.append('SS'); continue
            if l == '.TP': s.shape.append('TP'); tp = True; continue
            p = pieces(l)
            if re.search(r'\.[BIR]+ .*(?<!\\)[-~^]', l) or re.search(r'\\f[BI][^\\]*(?<!\\)[-~^]', l): s.loose.append(l)
            if tp: s.heads.append((sh, ss, p)); tp = False
            elif s.heads: s.body.setdefault(len(s.heads) - 1, []).extend(t for f, t in p if f == 'B')
            s.bold.update(t for f, t in p if f == 'B'); s.paths.update(t for f, t in p if f == 'I' and t[0] in '~$/')
            for m in re.finditer(r'(w31[\w.-]*) ?\((\d)\)', ''.join(t for f, t in p)): s.refs.append((m[1].rstrip('.'), m[2], sh))
    def under(s, sh, ss=None): return [(i, h) for i, (a, b, h) in enumerate(s.heads) if a == sh and (ss is None or b == ss)]
def text(h): return ''.join(t for f, t in h)
def keys(h): return [k.strip() for k in text(h).split(' = ')[0].split(', ')] if h[0][0] == 'B' else []

meson = rd('meson.build'); pages = re.findall(r"'([^']+)'", re.search(r'mans = \[(.*?)\]', meson, re.S)[1])
en = {p: Page('man/' + p) for p in sorted(os.listdir(R + '/man')) if p != 'pt'}; pt = {p: Page('man/pt/' + p) for p in sorted(os.listdir(R + '/man/pt'))}
check('toda pagina e instalada, nas duas linguas', len(pages) > 15 and set(pages) == set(en) == set(pt) and "install_man('man' / m)" in meson and "install_man('man/pt' / m, locale: 'pt')" in meson, (set(pages) ^ set(en), set(pages) ^ set(pt)))
progs = set(re.findall(r"executable\('(w31[\w-]*)'", meson)) | set(re.findall(r"'session/(w31-[a-z]+)'", meson)); same('todo programa instalado tem manual', {p[:-2] for p in en if p.endswith('.1')}, progs)

# ---- forma
ver = re.search(r"version: '([^']+)'", meson)[1]; bad = []
for d, ps in (('', en), ('pt/', pt)):
    for n, p in ps.items():
        nome, sec = n.rsplit('.', 1); th = plain(re.search(r'^\.TH (.*)', p.raw, re.M)[1])
        if not re.fullmatch(rf'{re.escape(nome.upper())} {sec} "\d{{4}}-\d\d-\d\d" "w31 {re.escape(ver)}" "{"Manual do w31" if d else "w31 Manual"}"', th): bad.append((d + n, th))
        if not re.search(rf'^\.SH (NAME|NOME)\n{re.escape(nome)} - \S', p.raw.replace(r'\-', '-'), re.M): bad.append((d + n, 'NAME'))
        if p.loose: bad.append((d + n, r'hifen ou til sem \- ou \(ti', p.loose))
        if '.nr HY 0' not in p.raw: bad.append((d + n, 'hifeniza'))
check('cabecalho, versao e nome de cada pagina', not bad, bad)
if shutil.which('groff') and shutil.which('preconv'): # sem isto o resto ainda vale: quem gera o pacote pode nao ter
    bad = []
    for d, ps in (('', en), ('pt/', pt)):
        for n in ps:
            r = subprocess.run(['groff', '-Kutf8', '-Tutf8', '-P-cbou', '-man', '-ww', '-rLL=80n', f'{R}/man/{d}{n}'], capture_output=True, text=True, encoding='utf-8'); larga = [l for l in r.stdout.split('\n') if len(l) > 80]
            if r.returncode or r.stderr or larga or 'w31' not in r.stdout or '\\' in r.stdout: bad.append((d + n, r.stderr, larga))
    check('o groff nao reclama de nada, e tudo cabe em 80 colunas', not bad, bad)
if shutil.which('lexgrog'): # e' como o "man -k" acha a pagina
    bad = [d + n for d, ps in (('', en), ('pt/', pt)) for n in ps if f'"{n.rsplit(".", 1)[0]} - ' not in subprocess.run(['lexgrog', f'{R}/man/{d}{n}'], capture_output=True, text=True, encoding='utf-8', env={**os.environ, 'LC_ALL': 'C.UTF-8'}).stdout]; check('o man -k acha todas', not bad, bad)

# ---- as duas linguas
SH = dict(zip('NAME|SYNOPSIS|DESCRIPTION|OPTIONS|COMMANDS|ACTIONS|SUBJECTS|KEYS|MOUSE|DESKTOPS|OUTPUT|EXIT STATUS|ENVIRONMENT|FILES|EXAMPLES|NOTES|SEE ALSO|GENERAL KEYS'.split('|'),
    'NOME|SINOPSE|DESCRIÇÃO|OPÇÕES|COMANDOS|AÇÕES|ASSUNTOS|TECLAS|MOUSE|DESKTOPS|SAÍDA|CÓDIGO DE SAÍDA|VARIÁVEIS DE AMBIENTE|ARQUIVOS|EXEMPLOS|NOTAS|VEJA TAMBÉM|CHAVES GERAIS'.split('|')))
for n in sorted(set(en) & set(pt)):
    a, b = en[n], pt[n]; dif = [x for x in ([SH.get(s, s) for s in a.sh] != b.sh and ('secoes', a.sh, b.sh), a.shape != b.shape and ('itens', len(a.shape), len(b.shape)), a.bold != b.bold and ('em negrito', a.bold - b.bold, b.bold - a.bold), a.paths != b.paths and ('arquivos', a.paths - b.paths, b.paths - a.paths),
        Counter(r[:2] for r in a.refs) != Counter(r[:2] for r in b.refs) and ('referencias',)) if x]
    check(f'{n}: ingles e portugues dizem o mesmo', not dif, dif)
bad = [(n, r) for n, p in en.items() for r in p.refs if f'{r[0]}.{r[1]}' not in en or (r[2] == 'SEE ALSO' and f'{r[0]}.{r[1]}' == n)]; check('toda pagina citada existe', not bad, bad)
fora = {n for n in en if n != 'w31.7'} - {f'{r[0]}.{r[1]}' for r in en['w31.7'].refs}; check('w31(7) leva a todas as outras', not fora, fora)

# ---- o que os programas aceitam
src = {os.path.relpath(os.path.join(d, f), R): None for d, _, fs in os.walk(R + '/src') for f in fs if f.endswith(('.c', '.h'))}
for p in src: src[p] = rd(p)
ses = {f: rd('session/' + f) for f in os.listdir(R + '/session')}; todo = '\n'.join([*src.values(), *ses.values()])
def func(p, name): return re.search(rf'^[^\n;]*\b{name}\([^\n;]*\) \{{.*?^\}}', src[p], re.S | re.M)[0]
opts = {}
for g in sorted(g for g in progs if g + '.1' in en):
    m = re.search(rf"executable\('{g}',(.*?)\binstall: true", meson, re.S); code = '\n'.join(src[p] for p in re.findall(r"'(src/[^']+\.c)'", m[1]) if not p.startswith('src/common')) if m else ses[g]
    opts[g] = set(re.findall(r'strcmp\(argv\[\w+\], "(--[a-z-]+)"\)' if m else r'"?\$1"? = (--[a-z]+)', code)); dito = {o for i, h in en[g + '.1'].under('OPTIONS') for o in re.findall(r'--[a-z-]+', text(h))}
    check(f'{g}: as opcoes do manual sao as que ele aceita', dito == opts[g], {'falta no manual': opts[g] - dito, 'nao existe': dito - opts[g]})
check('achou as opcoes no codigo', sum(map(len, opts.values())) >= 17, opts)
bad = [(n, t) for n, p in en.items() for t in p.bold for g, o in re.findall(r'(w31-[a-z]+) (--[a-z-]+)', t) if o not in opts[g]]; check('todo exemplo usa opcoes que existem', not bad, bad)
ctl = en['w31ctl.1']; acts = set(re.findall(r'\{ "([a-z-]+)", a_\w+ \}', src['src/wm/input.c'])); same('w31ctl(1) tem todas as acoes', {text(h).split()[0] for i, h in ctl.under('ACTIONS')}, acts)
cmd = func('src/wm/ipc.c', 'command'); same('e todos os outros comandos', {text(h).split()[0] for i, h in ctl.under('COMMANDS')}, set(re.findall(r'strcmp\(line, "([a-z]+)"', cmd)) - acts | {'win-' + a for a in re.findall(r'strcmp\(a, "([a-z]+)"', cmd)})
wm = '\n'.join(t for p, t in src.items() if p.startswith('src/wm/')); bad = {w for s in ('ACTIONS', 'COMMANDS') for i, h in ctl.under(s) for f, t in h if f == 'B' for w in re.findall(r'[a-z][a-z-]*', t) if f'"{w}"' not in wm and w not in acts and not w.startswith('win-')} - {'on'}; check('e todo argumento que ele mostra existe', not bad, bad) # on: tudo que nao e' off
args = {w for a in ('side', 'how') for w in re.findall(r'"([a-z-]+)"', re.search(rf'{a}\[\] = \{{(.*?)\}}', src['src/wm/input.c'])[1])}; same('posicoes e arranjos', {w for i, h in ctl.under('ACTIONS') if text(h).split()[0] in ('tile', 'arrange') for w in re.split(r'[ |]', text(h))[1:]}, args)
ap = set(re.findall(r'\{\s*"([a-z]+)",\s*"[^"]*",\s*"[^"]*"', re.search(r'applets\[\]\s*=\s*\{(.*?)\n\};', src['src/control/main.c'], re.S)[1])); same('w31-control(1) tem todos os assuntos', {text(h) for i, h in en['w31-control.1'].under('SUBJECTS')}, ap | {'pointer'})
same('w31-sound(1) tem todos os eventos', {text(h) for i, h in en['w31-sound.1'].under('OPTIONS', 'Events')}, set(re.findall(r'^([\w-]+)\s*=', rd('data/sounds.ini'), re.M)))

# ---- atalhos de fabrica: cada combinacao, com a sua acao ao lado
fab = dict(re.findall(r'\{\s*"([^"]+)",\s*"([^"]+)"\s*\}', src['src/common/keys.c'].split('key_ndefaults')[0])); tem, bad = {}, []
for i, h in en['w31.7'].under('KEYS'):
    t = re.sub(r'(\S+\+)1 \.\.\. \S+\+9', lambda m: ', '.join(m[1] + str(k) for k in range(1, 10)), text(h)); faz = {x.strip() for x in en['w31.7'].body[i]}
    for c in t.split(', '): tem[c] = faz
for c, a in fab.items():
    a = re.sub(r'^(desktop|send) \d+$', r'\1', a)
    if c in tem and a not in tem[c]: bad.append((c, a, tem[c]))
same('w31(7) tem todos os atalhos de fabrica', set(tem), set(fab)); check('e cada um com a acao certa', len(fab) > 80 and not bad, bad)

# ---- configuracao: as chaves de cada arquivo
def k_in(p, f, v='k'): return set(re.findall(rf'strcmp\({v}, "([\w-]+)"', func(p, f)))
dev = {k for k in re.findall(r'strcmp\(k, "([\w-]+)"', func('src/wm/devices.c', 'devices_conf'))}; suf = set(re.findall(r'strcmp\(n, "(-[\w-]+)"', func('src/wm/devices.c', 'devices_conf'))); nomes = set(re.findall(r'"(xkb-\w+)"', func('src/wm/keymap.c', 'keymap_conf'))) | k_in('src/wm/keymap.c', 'keymap_conf')
ini = en['w31-wm.ini.5']; ger = {k for i, h in ini.under('GENERAL KEYS') for k in keys(h)}; inp = {k for i, h in ini.under('[input]') for k in keys(h)}
same('w31-wm.ini(5): chaves gerais', ger, k_in('src/wm/input.c', 'conf_cb')); same('w31-wm.ini(5): teclado e mouse', {k for k in inp if not re.match('mouse-|touchpad-', k) or k in dev}, dev | nomes)
dos = {k for k in inp if re.match('mouse-|touchpad-', k) and k not in dev}; same('w31-wm.ini(5): o que vale por aparelho', {'-' + k.split('-', 1)[1] for k in dos}, suf); check('w31-wm.ini(5): secoes', all(f'strcmp(sec, "{s}")' in src['src/wm/input.c'] and f'[{s}]' in ini.sh for s in ('input', 'menu', 'keys')))
idle = set(re.findall(r'\[([a-z-]+)\]=', re.search(r'declare -A v=\((.*?)\)\n', ses['w31-idle'])[1])); cats = set(re.findall(r'"(LC_\w+)"', re.search(r'cats\[\] = \{(.*?)\}', src['src/control/intl.c'])[1])) | {'LANG'}
quer = {'bar.ini': k_in('src/bar/bar.c', 'conf_cb') | (k_in('src/bar/notify.c', 'conf_cb')), 'colors.ini': set(re.findall(r'"([a-z-]+)"', re.search(r'scol_key\[S_COUNT\]\s*=\s*\{(.*?)\};', src['src/common/draw.c'], re.S)[1])), 'pointer.ini': set(re.findall(r'ini_set\("pointer.ini", "", "(\w+)"', src['src/control/mouse.c'])),
    'displays.ini': set(re.findall(r'ini_set\("displays.ini", o\[i\].key, "(\w+)"', src['src/control/display.c'])), 'night.ini': k_in('src/bar/night.c', 'conf'), 'power.ini': idle | set(re.findall(r'strcmp\(k, "(lid-\w+)"', src['src/bar/lid.c'])) | k_in('src/bar/power.c', 'conf'), 'saver.ini': k_in('src/saver/anim.c', 'saver_set'),
    'sounds.ini': {'enabled'}, 'session.ini': cats, 'fileman.ini': k_in('src/fileman/main.c', 'conf_cb'), 'progman.ini': k_in('src/progman/progman.c', 'load_cb') | {'id'}, 'mines.ini': k_in('src/mines/mines.c', 'conf_cb') | {f'best{i}' for i in range(3)}}
doc = en['w31.ini.5']; arqs = [b for a, b, h in doc.heads if a == 'DESCRIPTION']; todos = re.findall(r'^\.SS (\S+)', doc.raw, re.M)
for f, ks in quer.items(): same(f'w31.ini(5): chaves de {f}', {k for i, h in doc.under('DESCRIPTION', f) for k in keys(h)}, ks)
usados = set(re.findall(r'"([a-z]+\.ini)"', todo)) | set(re.findall(r'/([a-z]+\.ini)\b', todo)) | {'bar.pos'}; same('w31.ini(5): todo arquivo que alguem le', set(todos), usados)
secs = {m for t in doc.bold for m in re.findall(r'^\[(\w+)\]', t)}; bad = {s for s in secs if f'"{s}"' not in todo and f'[{s}]' not in todo and f' {s} ' not in ses['w31-sound']}; check('w31.ini(5): toda secao existe', len(secs) > 15 and not bad, bad)
soltos = {t for p in en.values() for t in p.paths if re.match(r'~/\.config/w31/[a-z.]+$|\$XDG_RUNTIME_DIR/', t)}; bad = {t for t in soltos if os.path.basename(t) not in todo}; check('todo arquivo de trabalho citado e usado', len(soltos) > 15 and not bad, bad)
fixos = {t for p in en.values() for t in p.paths if re.match(r'/usr/(share|lib)|/etc/xdg', t)}; onde = meson + "'w31'"; bad = {t for t in fixos if os.path.basename(t) not in onde and os.path.basename(t) != 'w31'}; check('todo arquivo instalado citado e instalado', len(fixos) > 5 and not bad, bad)

# ---- variaveis de ambiente
DENTRO = {'W31_RETRY', 'W31_LOGIN', 'W31_SESSION_PID', 'W31_DATADIR', 'W31_VERSION', 'W31_FITS', 'W31_MINES_SEED', 'W31_POWER_SUPPLY', 'W31_MINUTE', 'W31_SHELLS'} # entre as nossas partes, ou dos testes
cod = {v for v in re.findall(r'\bW31_[A-Z_]+\b', re.sub(r'//[^\n]*|/\*.*?\*/', '', todo)) if not v.endswith('_')} - DENTRO; cod = {v for v in cod if not re.search(rf'#(define|ifndef) {v}\b', todo)}
dito = {v for p in en.values() for t in p.bold for v in re.findall(r'\bW31_[A-Z_]+', t)}; same('toda variavel de ambiente nossa', dito, cod)

if os.path.exists(R + '/packaging/w31.spec') and os.path.exists(R + '/docs'): # ao gerar o pacote so vai o que ele leva
    spec = rd('packaging/w31.spec'); check('o pacote leva os manuais', all(f'%{{_mandir}}/{d}man{s}/w31*' in spec for d in ('', 'pt/') for s in '157') and all(re.search(r'\bsession\b.*\bman\b', rd('packaging/' + f)) for f in ('build-rpm.sh', 'build-in-vm.sh')))
print(f'{fails} falha(s)'); sys.exit(fails > 0)
