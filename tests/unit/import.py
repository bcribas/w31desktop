"""Leitura dos arquivos do Windows 3.1 e o importador ("w31-control --import"), com arquivos fabricados em winfiles.py."""
import os, re, shutil, subprocess, sys, tempfile, zipfile
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import winfiles as w
winres, control = sys.argv[1:3]; fails = 0
T = tempfile.mkdtemp(prefix='w31-teste-', dir=os.environ.get('TMPDIR', '/var/tmp'))
def check(n, ok, info=''):
    global fails; fails += not ok; print(('ok    ' if ok else 'FALHOU'), n, '' if ok else info, flush=True)
def P(*a): return os.path.join(T, *a)
def put(n, d):
    os.makedirs(os.path.dirname(P(n)), exist_ok=True); open(P(n), 'wb').write(d); return P(n)
def see(f): r = subprocess.run([winres, f], capture_output=True, text=True); return r.stdout + r.stderr
def cor(i): return 'ff%02x%02x%02x' % w.PAL[i]
def imp(src, home='casa'):
    env = {**os.environ, 'HOME': P(home), 'XDG_DATA_HOME': P(home, 'data'), 'XDG_CACHE_HOME': P(home, 'cache')}; env.pop('WAYLAND_DISPLAY', None); os.makedirs(P(home), exist_ok=True)
    r = subprocess.run([control, '--import', src], capture_output=True, text=True, env=env, timeout=100); d = P(home, 'data', 'w31', 'win31')
    return r.returncode, r.stdout.split(), {f: open(os.path.join(d, f), 'rb').read() for f in (os.listdir(d) if os.path.isdir(d) else [])}, r.stderr
try:
    # ---- cada formato, com a cor certa, o canto transparente e a melhor versao (16 cores) escolhida
    for nome, d, cores in (('a.ico', w.ico(9), [9]), ('b.exe', w.ne(9, 10, 12), [9, 10, 12]), ('c.dll', w.ne(*range(1, 16)), list(range(1, 16))), ('d.exe', w.pe(4, 2), [4, 2])):
        o = see(put('f/' + nome, d)); got = re.findall(r'32x32:(\w+),(\w+),(\w+)', o)
        check(f'{nome}: {len(cores)} icone(s)', f'icones={len(cores)} ' in o and 'comprimido=0' in o, o)
        check(f'{nome}: cores e transparencia', got == [(cor(c), '00000000', cor(c)) for c in cores], (got, [cor(c) for c in cores]))
    for nome, d in (('curto', w.ne(3)), ('longo', w.ne(*range(1, 16))), ('wav', w.wav(300))):
        o = see(put('f/%s.ex_' % nome, w.szdd(d, 'E'))); check(f'SZDD {nome}: descomprime inteiro', f'comprimido=1 ultima=E tamanho={len(d)} ' in o, o)
    o = see(put('f/lixo.exe', b'MZ' + os.urandom(3000))); check('lixo: nenhum icone', 'icones=0' in o, o)
    # ---- estragados de todo jeito: nenhum pode derrubar o programa
    ps = [(n, subprocess.Popen([winres, '--fuzz', P('f', n)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)) for n in ('a.ico', 'b.exe', 'd.exe', 'curto.ex_')]
    for n, p in ps: o = p.communicate(timeout=100)[0]; check(f'20 mil versoes estragadas de {n}', p.returncode == 0, (p.returncode, o[-1500:]))
    # ---- importador: pasta com tudo
    w.encher(P('micro')); r, o, a, e = imp(P('micro'))
    want = {'PROGMAN.EXE', 'WINFILE.EXE', 'CONTROL.EXE', 'WINMINE.EXE', 'MORICONS.DLL', 'NT.EXE', 'CASA.ICO', 'CALC.EXE', 'CLOCK.EXE', 'TADA.WAV', 'DING.WAV', 'CHORD.WAV'}
    check('pasta e disquete: acha tudo, com o nome de fabrica', r == 0 and set(a) == want, (r, sorted(a), e))
    check('conta icones, arquivos e sons', o == ['26', '9', '3'], o)
    check('do disquete, descomprimido e igual', a.get('CALC.EXE') == w.ne(3) and a.get('CHORD.WAV') == w.wav(220) and a.get('CLOCK.EXE') == w.ne(6))
    check('nada fica executavel', not any(os.access(P('casa/data/w31/win31', f), os.X_OK) for f in a))
    r, o2, b, _ = imp(P('micro')); check('de novo: nada em dobro', o2 == o and set(b) == want, (o2, sorted(b)))
    put('outro/PROGMAN.EXE', w.ne(5)); r, _, b, _ = imp(P('outro')); check('mesmo nome, outro conteudo: guarda os dois', b.get('PROGMAN-2.EXE') == w.ne(5) and b['PROGMAN.EXE'] == a['PROGMAN.EXE'], sorted(b))
    # ---- so o disquete, e um .zip
    r, o, b, _ = imp(P('micro/DISCOS/DISCO1.IMG'), 'c2'); check('imagem sozinha', set(b) == {'CALC.EXE', 'CLOCK.EXE', 'CHORD.WAV'}, (o, sorted(b)))
    if shutil.which('bsdtar'):
        with zipfile.ZipFile(P('w.zip'), 'w') as z:
            for d, _, fs in os.walk(P('micro')):
                for f in fs: z.write(os.path.join(d, f), os.path.relpath(os.path.join(d, f), P('micro')))
        r, o, b, _ = imp(P('w.zip'), 'c3'); check('pacote .zip', set(b) == want, (o, sorted(b))); check('sem sobras da extracao', os.listdir(P('c3/cache/w31')) == [], os.listdir(P('c3/cache/w31')))
        with zipfile.ZipFile(P('mau.zip'), 'w') as z: z.writestr('../../fora.ico', w.ico(9)); z.writestr('../fora.ico', w.ico(9))
        imp(P('mau.zip'), 'c4'); check('pacote malicioso nao escreve fora', not [f for d, _, fs in os.walk(P('c4')) for f in fs if f == 'fora.ico'])
    # ---- lugares ruins
    os.makedirs(P('vazia')); r, o, b, _ = imp(P('vazia'), 'c5'); check('pasta vazia', r == 0 and o == ['0', '0', '0'] and not b, (r, o))
    r, o, b, _ = imp(P('nao-existe'), 'c5'); check('lugar que nao existe', r == 1 and not o, (r, o))
    os.makedirs(P('elos')); os.symlink('/etc/passwd', P('elos/A.ICO')); os.symlink(P('micro'), P('elos/laco')); os.symlink('..', P('elos/X.EXE')); r, o, b, _ = imp(P('elos'), 'c6'); check('nao segue elos simbolicos', o == ['0', '0', '0'], (o, sorted(b)))
    f = w.floppy([('A.EXE', w.ne(3))]); mau = bytearray(f); mau[512 + 3:512 + 9 * 512] = b'\x02\x20\x00' * 1535; put('mau/A.IMG', bytes(mau)); r, o, b, _ = imp(P('mau'), 'c7'); check('disquete com corrente em circulo termina', r in (0, 1), r)
    put('dentro/' + 'B' * 60 + ';rm -rf.ICO', w.ico(9)); r, o, b, _ = imp(P('dentro'), 'c8'); check('nome esquisito vira nome simples', len(b) == 1 and re.fullmatch(r'[A-Z0-9._~!$-]+', next(iter(b))), sorted(b))
finally:
    if '/w31-teste-' in T: shutil.rmtree(T, ignore_errors=True)
print(f'{fails} falha(s)'); sys.exit(fails > 0)
