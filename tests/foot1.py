# A configuracao recomendada do foot (docs/foot.ini): o foot a aceita sem reclamar, e as cores, a letra e o tamanho sao os prometidos
from lib import *
ini_ = open(ROOT + '/docs/foot.ini').read(); subprocess.run(SSH + ['mkdir -p ~/foot31; cat > ~/foot31/foot.ini'], input=ini_, text=True)
sh('killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman)'); move(1500, 950)
def pal(sec): return dict(re.findall(r'^(\w+)=([0-9a-f]{6})$', ini_.split(f'[{sec}]')[1].split('\n[')[0], re.M))
def rgb(h): return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
def lum(h): return sum(k * ((v / 255 / 12.92) if v / 255 <= .03928 else ((v / 255 + .055) / 1.055) ** 2.4) for k, v in zip((.2126, .7152, .0722), rgb(h)))
def contrast(a, b): x, y = sorted((lum(a), lum(b))); return (y + .05) / (x + .05)
try:
    o = sh('foot -c ~/foot31/foot.ini --check-config 2>&1; echo r=$?').strip(); check('foot --check-config nao reclama de nada', o == 'r=0', o)
    d, l = pal('colors-dark'), pal('colors-light'); check('as 16 cores nos dois temas', all(f'{p}{i}' in t for t in (d, l) for p in ('regular', 'bright') for i in range(8)), (len(d), len(l)))
    ruim = [(n, k, round(contrast(t[k], t['background']), 1)) for n, t in (('preto', d), ('branco', l)) for k in t if re.match('(regular|bright)[1-7]$|foreground$', k) and contrast(t[k], t['background']) < 2.9]; check('toda cor se le sobre o fundo', not ruim, ruim)
    sh(r'''cat > ~/foot31/cores.sh <<'FIM'
printf '\033[H\033[2J'; echo 'C:\>dir /w'; echo 'ação, coração, ÀÉÎÕÜ ─┐│└┘ ╔═╗ █▓▒░'
for i in 0 1 2 3 4 5 6 7; do printf "\033[4${i}m        "; done; printf '\033[0m\n'; for i in 0 1 2 3 4 5 6 7; do printf "\033[10${i}m        "; done; printf '\033[0m\n'
printf '\033[31mvermelho \033[1mnegrito\033[0m normal \033[1mnegrito\033[0m\n'; sleep .7; stty size > ~/foot31/tam; sleep 100
FIM
app f foot -c ~/foot31/foot.ini -T prompt sh ~/foot31/cores.sh; waitwin 1; sleep 1.2'''); w = st().wins[0]; im = grab().crop((w.x, w.y, w.x + w.w, w.y + w.h)); shot('foot-prompt')
    check('80 colunas por 25 linhas', sh('cat ~/foot31/tam').strip() == '25 80', sh('cat ~/foot31/tam')); n = {i: count(im, rgb(d[f'{p}{i}'])) for p in ('regular', 'bright') for i in range(1, 7)}; check('as cores na tela sao exatamente essas', all(v > 700 for v in n.values()) and count(im, (0, 0, 0)) > im.size[0] * im.size[1] * .5, n)
    check('a letra e\' de bitmap: sem tons intermediarios', len(im.getcolors(1 << 20)) <= 24, len(im.getcolors(1 << 20))); check('negrito fica na cor clara', count(im, (255, 255, 255)) > 100)
    sh('w31ctl win-focus ' + w.id); time.sleep(.3); key('ctrl-shift-f10'); time.sleep(.8); im = grab().crop((w.x, w.y, w.x + w.w, w.y + w.h)); shot('foot-claro'); check('Ctrl+Shift+F10: o tema claro', count(im, (255, 255, 255)) > im.size[0] * im.size[1] * .5 and count(im, rgb(l['regular4'])) > 700)
finally: sh('killapps; rm -rf ~/foot31')
finish()
