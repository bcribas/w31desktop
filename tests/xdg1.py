# Programas padrao: o que se escolhe no Painel vale para o xdg-open, para o GIO e para o Gerenciador de Arquivos, em todo tipo de arquivo.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
TIPOS = 'text/plain;application/pdf;image/jpeg;image/png;image/svg+xml;audio/mpeg;audio/flac;video/mp4;text/calendar;application/zip;application/x-compressed-tar;x-scheme-handler/mailto;'
backup(); sh(r'''killapps; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); [ -e ~/.config/w31-mimeapps.list ] && mv ~/.config/w31-mimeapps.list ~/mimebak
mkdir -p ~/.local/share/applications ~/tipos; cd ~/tipos; rm -f ~/aberto
for n in um dois; do printf '#!/bin/bash\necho %s "${1##*/}" >> ~/aberto\n' $n > ~/prova-$n; chmod +x ~/prova-$n
printf "[Desktop Entry]\nType=Application\nName=Prova $n\nExec=$HOME/prova-$n %%u\nMimeType=''' + TIPOS + r'''\n" > ~/.local/share/applications/prova-$n.desktop; done; update-desktop-database ~/.local/share/applications
echo oi > a.txt; echo '# oi' > a.md; printf 'import os\n' > a.py; printf '#include <stdio.h>\nint main(void){return 0;}\n' > a.c; printf 'BEGIN:VCALENDAR\nEND:VCALENDAR\n' > a.ics; tar czf a.tar.gz a.txt; python3 -c "import zipfile; z=zipfile.ZipFile('a.zip','w'); z.writestr('x','y'); z.close()"
printf 'ID3\x03\x00\x00\x00\x00\x00\x00' > a.mp3; printf '%%PDF-1.4\n' > a.pdf; echo '<svg xmlns="http://www.w3.org/2000/svg"/>' > a.svg; cp a.txt 'com espaço.txt' ''')
def ordem(t): return sh(f'python3 -c "from gi.repository import Gio; print(*[a.get_id() for a in Gio.AppInfo.get_all_for_type(\'{t}\')])"').split()
CATS = [('alt-x', 'text/plain', ['a.txt', 'a.md', 'a.py', 'a.c', 'com espaço.txt']), ('alt-p', 'application/pdf', ['a.pdf']), ('alt-h', 'image/jpeg', ['a.svg']), ('alt-u', 'audio/mpeg', ['a.mp3']), ('alt-l', 'text/calendar', ['a.ics']), ('alt-r', 'application/zip', ['a.zip', 'a.tar.gz']), ('alt-m', 'x-scheme-handler/mailto', ['mailto:x'])]
def abre(cmd): # como um terminal da sessao abriria
    fs = [f for _, _, l in CATS for f in l]; sh('rm -f ~/aberto; cat > ~/abre.sh <<\'X\'\ncd ~/tipos\n' + '\n'.join(f"{cmd} '{f}'" for f in fs) + '\nsleep 1\nX\nsystemd-run --user -q --wait --collect bash ~/abre.sh'); r = until(lambda: (lambda l: l if len(l) >= len(fs) else None)(sh('sort ~/aberto 2>/dev/null').splitlines()), 5) or sh('cat ~/aberto').splitlines()
    return r, fs
for quem in ('um', 'dois'):
    ctl('programs')
    for tecla, tipo, _ in CATS: # o combo comeca no padrao atual
        o = ordem(tipo); key(tecla, 'home', *['down'] * o.index(f'prova-{quem}.desktop'))
    shot(f'padrao-{quem}'); key('ret'); until(lambda: not st()['w31-control'], 3); lista = sh('cat ~/.config/w31-mimeapps.list'); check(f'{quem}: o Painel grava sem espacos em volta do =', f'text/plain=prova-{quem}.desktop' in lista and ' =' not in lista and '= ' not in lista, lista)
    for cmd in ('xdg-open', 'gio open'):
        r, fs = abre(cmd); falta = [f for f in fs if f'{quem} {f}' not in r]; check(f'{quem}: {cmd} abre tudo com o escolhido', not falta and len(r) == len(fs), (falta, r))
ctl('programs'); key('alt-g'); time.sleep(.8); key('ret'); until(lambda: not st()['w31-control'], 3); lista = sh('cat ~/.config/w31-mimeapps.list'); check('Do GNOME desfaz tudo', 'prova' not in lista, lista)
check('e o padrao do GNOME nao mudou', 'prova' not in sh('XDG_CURRENT_DESKTOP=GNOME gio mime text/plain | head -1; cat ~/.config/mimeapps.list 2>/dev/null'))
sh('killapps; rm -f ~/.local/share/applications/prova-*.desktop ~/prova-* ~/aberto ~/abre.sh ~/.config/w31-mimeapps.list; rm -rf ~/tipos; update-desktop-database ~/.local/share/applications; [ -e ~/mimebak ] && mv ~/mimebak ~/.config/w31-mimeapps.list'); restore(); finish()
