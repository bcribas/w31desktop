# Programas do GNOME com o tema cinza: textos legiveis tambem para quem prefere o modo escuro, e nenhuma cor da libadwaita esquecida.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
antes = sh('gsettings get org.gnome.desktop.interface color-scheme').strip() or "'default'"
# ---- a libadwaita instalada nao tem cor que o nosso tema nao defina (uma versao nova pode trazer outras)
falta = sh(r'''t=$XDG_RUNTIME_DIR/w31-theme/adw; c=$(gresource extract /usr/lib64/libadwaita-1.so.0 /org/gnome/Adwaita/styles/gtk.css)
for v in $(grep -oE '\-\-[a-z-]+: *@[a-z_]+' <<< "$c" | sed 's/:.*//' | sort -u); do for f in gtk gtk-dark gtk-hc gtk-hc-dark; do n=${v#--}
	grep -qE -- "$v: *[^ ]" $t/$f.css && grep -q "@define-color ${n//-/_} " $t/$f.css || echo "$f: $v"; done; done; grep -o '{[a-z-]*}' $t/*.css''')
check('todas as cores da libadwaita tem valor no tema', not falta.strip(), falta[:600])
n = sh(r"grep -oE '\-\-[a-z-]+: *@[a-z_]+' <<< $(gresource extract /usr/lib64/libadwaita-1.so.0 /org/gnome/Adwaita/styles/gtk.css) | sort -u | wc -l"); check('(e a lista dela foi lida)', int(n or 0) > 30, n)
# ---- e na tela: o Sobre do Terminal, do Editor de Texto e do Arquivos
APPS = [('org.gnome.Ptyxis', 'ptyxis'), ('org.gnome.TextEditor', 'gnome-text-editor'), ('org.gnome.Nautilus', 'nautilus --new-window')]
def rows(im, x0, x1, y0, y1): # faixas brancas (as linhas da lista): quantos pontos escuros de texto em cada uma
    out, y = [], y0
    while y < y1:
        def white(y): return sum(im.getpixel((x, y)) == (255, 255, 255) for x in range(x0, x1, 4)) > (x1 - x0) / 4 * .55
        if not white(y): y += 1; continue
        a = y
        while y < y1 and white(y): y += 1
        if y - a > 25: out.append(sum(max(im.getpixel((x, yy))) < 110 for yy in range(a + 3, y - 3) for x in range(x0 + 12, x1 - 60)))
    return out
for sch in ('prefer-dark', 'default'):
    sh(f'gsettings set org.gnome.desktop.interface color-scheme {sch}; killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman)')
    for i, (a, cmd) in enumerate(APPS):
        sh(f'app g{i} {cmd}'); w = wait(lambda s: s[a] and s[a].w, 12)[a]
        if not w: check(f'{a} abriu ({sch})', False, st()); continue
        sh(f'w31ctl win-at {w.id} 400 60 800 900; sleep 1; gapplication action {a} about'); time.sleep(1.8)
        until(lambda: len(rows(grab(), 640, 960, 70, 940)) > 1, 5); time.sleep(.4); im = grab(); r = rows(im, 640, 960, 70, 940)
        if '-v' in sys.argv: shot(f'dark-{sch}-{i}')
        check(f'{cmd.split()[0]}, Sobre ({sch}): textos escuros nas linhas brancas', len(r) >= 2 and min(r) > 25, r)
        if i == 0: check(f'o fundo atras do Sobre so escurece, nao some ({sch})', len(im.crop((410, 70, 600, 130)).getcolors(1 << 20)) > 4)
        sh('killapps')
    sh('app ad adwaita-1-demo'); w = wait(lambda s: s['org.gnome.Adwaita1.Demo'] and s['org.gnome.Adwaita1.Demo'].w, 12)['org.gnome.Adwaita1.Demo']
    if w: # demonstracao da biblioteca: barra lateral e paginas sem texto claro sobre fundo claro
        sh(f'w31ctl win-at {w.id} 200 60 1000 700'); time.sleep(1); im = grab(); side = im.crop((200, 200, 400, 700))
        check(f'barra lateral cinza com letras pretas ({sch})', count(side, (192, 192, 192)) > 30000 and sum(n for n, c in side.getcolors(1 << 20) if max(c) < 60) > 400)
        if '-v' in sys.argv: shot(f'dark-{sch}-demo')
sh(f'killapps; gsettings set org.gnome.desktop.interface color-scheme {antes}')
finish()
