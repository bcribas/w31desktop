# Foto da tela: arquivo, area de transferencia, som, clarao (que nao sai na foto), pedaco, desistir, e o aviso quando nao da certo
# limite: 240 segundos
from lib import *
import io, threading
from PIL import Image, ImageChops
def pics(): return sh('ls -t ~/fotos 2>/dev/null').split() # a mais nova primeiro
def fetch(f): return Image.open(io.BytesIO(subprocess.run(SSH + ['cat ~/fotos/' + f], capture_output=True).stdout)).convert('RGB')
def later(t, *k): threading.Timer(t, lambda: key(*k)).start()
FILM = r'''rm -rf ~/filme; mkdir ~/filme; (sleep .25; CMD) >/dev/null 2>&1 &
for i in $(seq 10 34); do grim -t ppm ~/filme/$i.ppm; done; wait
python3 -I - <<'FIM'
import glob, os
for f in sorted(glob.glob(os.path.expanduser('~/filme/*.ppm'))):
    d = open(f, 'rb').read()[-1600 * 1000 * 3:]
    r = lambda xs: [d[(y * 1600 + x) * 3] for y in range(700, 990, 29) for x in xs]
    a, b = r((300, 500)), r((1300, 1500)); print(sum(a) // len(a), sum(b) // len(b))
FIM
rm -rf ~/filme'''
def film(cmd): return [tuple(map(int, l.split())) for l in sh(FILM.replace('CMD', cmd)).splitlines()] # a claridade (vermelho) de cada quadro, nos dois lados da tela
backup(); sh('''rm -f ~/.config/w31/{sounds,bar,wm}.ini; w31ctl reload; w31ctl desktop 1; killapps; w31ctl win-minimize $(idof w31-progman)
[ -e ~/udirs.w31 ] || cp ~/.config/user-dirs.dirs ~/udirs.w31 2>/dev/null; chmod 700 ~/fotos 2>/dev/null; rm -rf ~/fotos; echo 'XDG_PICTURES_DIR="$HOME/fotos"' > ~/.config/user-dirs.dirs; wl-copy nada >/dev/null 2>&1; sleep .5'''); move(800, 700); until(bar, 10); time.sleep(1.2)
try:
    antes = grab(); later(.5, 'print'); h = heard('sleep 1.6', 2.2); p = pics(); check('Print guarda em Imagens, criando a pasta', len(p) == 1 and re.fullmatch(r'\d{4}-\d\d-\d\d-\d{6}\.png', p[0]), p); check('com o som da maquina', h == ['shutter.wav'], h)
    im = fetch(p[0]); d = ImageChops.difference(im, antes).crop((0, 100, 1600, 1000)).getbbox(); check('a foto e a tela inteira, sem o clarao nela', im.size == (1600, 1000) and d is None, (im.size, d)); check('e vai para a area de transferencia', sh('wl-paste -t image/png | cmp - ~/fotos/' + p[0] + ' && echo igual').strip() == 'igual', sh('wl-paste -l'))
    f = film('w31-shot'); base = f[0]; check('a tela pisca e volta', max(a for a, _ in f) > base[0] + 25 and max(b for _, b in f) > base[1] + 25 and f[-1] == base, f)
    sh('w31-shot & w31-shot; wait'); check('duas no mesmo segundo nao se apagam', len(pics()) == 4, pics())
    # um pedaco
    key('shift-print'); time.sleep(.8); drag(1201, 301, 1500, 500); time.sleep(1.2); n = pics(); im = fetch(n[0]); check('Shift+Print: so o pedaco escolhido', len(n) == 5 and abs(im.size[0] - 300) <= 2 and abs(im.size[1] - 200) <= 2, (n, im.size)); move(800, 700)
    f = film('w31ctl flash 1200 650 400 350'); check('e so ele pisca', max(b for _, b in f) > f[0][1] + 25 and max(a for a, _ in f) == f[0][0] and f[-1] == f[0], f)
    later(.6, 'shift-print'); later(1.8, 'esc'); h = heard('sleep 2.4', 3); check('Esc desiste: sem foto, sem som, sem aviso', len(pics()) == 5 and h == [], (pics(), h))
    ini('animation', 'off'); f = film('w31ctl flash'); check('sem animacoes: um clarao so, mais fraco', max(a for a, _ in f) > f[0][0] + 20 and len({a for a, _ in f}) == 2 and f[-1] == f[0], f); sh('rm -f ~/.config/w31/wm.ini; w31ctl reload')
    sh('for a in "0 0 0 0" "-5 -5 3 3" x "99999 0 5 5" "1 2 3"; do w31ctl flash $a; done; sleep .5'); check('um pedaco absurdo nao quebra nada', st().n >= 1 and grab().getpixel((800, 700)) == antes.getpixel((800, 700)))
    sh('chmod 500 ~/fotos'); later(.5, 'print'); h = heard('sleep 1.6', 2.4); shot('foto-falhou'); check('pasta sem permissao: avisa em vez de fingir', 'shutter.wav' not in h and h and len(pics()) == 5, h); sh('chmod 700 ~/fotos')
    sh(r'''cat > ~/.config/w31/wm.ini <<'FIM'
[keys]
Super+F7 = exec f="$(xdg-user-dir PICTURES)/$(date +%F-%H%M%S).png"; grim "$f" && wl-copy < "$f"
FIM
w31ctl reload'''); time.sleep(.5); later(.5, 'meta_l-f7'); h = heard('sleep 1.6', 2.2); check('atalho gravado por uma versao antiga ganha o som', 'shutter.wav' in h and len(pics()) == 6, (h, pics()))
finally: sh('chmod 700 ~/fotos; rm -rf ~/fotos ~/filme; if [ -e ~/udirs.w31 ]; then mv ~/udirs.w31 ~/.config/user-dirs.dirs; else rm -f ~/.config/user-dirs.dirs; fi; pkill -x w31-bar; killapps'); restore()
finish()
