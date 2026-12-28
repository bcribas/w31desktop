# Gerenciador de Arquivos: miniaturas, busca, compactar, arrastar, favoritos, ocultos, janelas, abrir, lixeira
from lib import *
import io
from PIL import Image
import fm1
from fm1 import *
sh(SETUP + 'rm -rf ~/.cache/thumbnails; cp ~/.config/gtk-3.0/bookmarks ~/bm.bak 2>/dev/null; rm -f ~/.config/gtk-3.0/bookmarks; w31ctl desktop 1; killapps')
L = 'cd ~/lab; '; w = fm('~/lab')
P = lambda x, y: (w.x + x, w.y + y)
R = lambda i: P(262, 73 + 9 + 18 * i) # linha i da lista (visao Nome)
def grab(): return Image.open(io.BytesIO(subprocess.run(SSH + ['. ~/w31/tests/env.sh; grim -'], capture_output=True).stdout)).convert('RGB')
title = lambda: st()['w31-fileman'].title
n = names(); check('lista, pastas primeiro', n == ['atalho', 'Fotos', 'Musicas', 'Projetos', 'Vazia', 'binario', 'capa.jpg', 'dados.bin', 'filme.mkv', 'fotos.zip', 'leia-me.txt', 'musica.mp3', 'planilha.ods', 'programa.c', 'Relatório de março.odt', 'script.sh'], n)
sh(L + 'touch aaa.txt; rm filme.mkv'); time.sleep(.8); n = names(); check('mudancas de fora aparecem sozinhas', 'aaa.txt' in n and 'filme.mkv' not in n, n); sh(L + 'rm aaa.txt; touch filme.mkv'); time.sleep(.8)
key('ctrl-h'); time.sleep(.5); check('ocultos (Ctrl+H)', '.oculto' in names()); key('ctrl-h'); time.sleep(.5)
# arrastar
drag(*R(11), *R(5)); time.sleep(.6); shot('fm-arrastar'); check('arrastar pede confirmacao', len(st().wins) == 2, st()); key('ret'); ck('arrastar para uma pasta move', L + 'ls Vazia; ls leia-me.txt 2>/dev/null', 'leia-me.txt'); time.sleep(.6)
key('ctrl-z'); ck('desfazer', L + 'ls Vazia; ls leia-me.txt 2>/dev/null', 'leia-me.txt'); time.sleep(.5)
qmp.key('ctrl', True); drag(*R(11), *R(5)); qmp.key('ctrl', False); time.sleep(.6); key('ret'); ck('Ctrl+arrastar copia', L + 'ls Vazia leia-me.txt', 'leia-me.txt\n\nVazia:\nleia-me.txt'); time.sleep(.5)
drag(*P(560, 200), *P(236, 330)); time.sleep(.2); key('delete'); time.sleep(.8); n = sh(L + 'ls').split(); check('laco escolhe varios', len(n) < 14, n); shot('fm-laco'); key('ctrl-z'); ck('e desfaz a exclusao de varios', L + 'ls | wc -l', '16'); time.sleep(.6)
# miniaturas
go('Fotos'); key('ctrl-3'); time.sleep(3); shot('fm-miniaturas'); c = sh('ls ~/.cache/thumbnails/normal | wc -l').strip(); check('miniaturas no cache comum', c == '7', c)
u = sh("printf 'file:///home/dev/lab/Fotos/foto1.jpg' | md5sum | cut -c1-32").strip(); check('com nome e data do padrao', 'Thumb::MTime' in sh(f'identify -verbose ~/.cache/thumbnails/normal/{u}.png | grep Thumb'))
im = grab().crop((w.x + 226, w.y + 75, w.x + 800, w.y + 175)); check('miniaturas na tela', len(set(im.getdata())) > 1000, len(set(im.getdata()))); key('ctrl-1'); go('..')
# busca
key('ctrl-f'); time.sleep(.3); typ('foto'); key('ret'); time.sleep(1.2); t = title(); shot('fm-busca'); check('busca por nome', '(8)' in t, t); key('ctrl-w'); time.sleep(.3)
key('ctrl-f'); time.sleep(.3); typ('*.txt'); key('alt-c'); typ('mundo'); key('ret'); time.sleep(1.2); t = title(); check('busca por texto', '*.txt (2)' in t, t); key('ctrl-w'); time.sleep(.3)
# compactar e extrair
key('home'); typ('Fot'); key('alt-f', 's'); time.sleep(.4); shot('fm-compactar'); key('ret'); ck('compactar', L + 'bsdtar -tf Fotos.zip | wc -l', '8', 8); time.sleep(.6)
key('alt-f', 'x'); ck('extrair ao lado', L + 'diff -r Fotos "Fotos (2)" && echo igual', 'igual', 8); time.sleep(.5); check('nada provisorio sobra', not sh(L + 'ls -A | grep -e extraindo -e compactando').strip())
sh(L + 'rm -rf "Fotos (2)" Fotos.zip'); time.sleep(.6); key('home'); typ('fotos.'); key('alt-f', 'x'); ck('varios arquivos ficam numa pasta', L + 'ls fotos', 'foto1.jpg\nfoto2.jpg', 8); sh(L + 'rm -r fotos'); time.sleep(.6)
# favoritos
key('home'); typ('Proj'); key('ctrl-d'); time.sleep(.4); check('favorito no arquivo comum', sh('cat ~/.config/gtk-3.0/bookmarks').strip() == 'file:///home/dev/lab/Projetos'); shot('fm-favorito'); key('ctrl-d'); time.sleep(.3); check('tirar dos favoritos', not sh('cat ~/.config/gtk-3.0/bookmarks').strip())
# abrir programa
key('home'); typ('scri'); key('ret'); time.sleep(.5); shot('fm-executar'); check('programa pergunta antes', len(st().wins) == 2 and not sh(L + 'cat rodou 2>/dev/null').strip()); key('alt-r'); ck('executar', L + 'cat rodou', 'oi'); time.sleep(.5)
# permissoes
key('home'); typ('prog'); key('alt-ret'); time.sleep(.5); s = st(); d = s.wins[-1]; key('alt-n'); 
for _ in range(5): key('tab')
shot('fm-permissoes'); key('spc', 'ret'); time.sleep(.4); m = sh(L + 'stat -c %a programa.c').strip(); check('mudar permissao', m != '644', m)
# lixeira
key('delete'); time.sleep(.5); go('trash:///'); n = names(); check('lixeira lista', n == ['programa.c'], n); shot('fm-lixeira'); key('ctrl-a', 'alt-f', 'r'); ck('restaurar', L + 'ls programa.c', 'programa.c')
sh('touch ~/lab/fora; gio trash ~/lab/fora'); time.sleep(.5); key('alt-d', 't'); time.sleep(.3); key('ret'); ck('esvaziar a lixeira', 'ls ~/.local/share/Trash/files', '')
key('alt-f4'); wait(lambda s: not s['w31-fileman'], 4)
# guarda as janelas
fm(); go('lab'); key('ctrl-2', 'ctrl-n'); time.sleep(.4); go('Fotos'); key('shift-f4'); time.sleep(.4); shot('fm-lado'); key('alt-f4'); wait(lambda s: not s['w31-fileman'], 4); c = sh('cat ~/.config/w31/fileman.ini'); check('janelas guardadas', '1 = file:///home/dev/lab|1|' in c and '2 = file:///home/dev/lab/Fotos|1|' in c, c)
fm(); shot('fm-volta'); 
# entre dois programas
key('alt-f4'); wait(lambda s: not s['w31-fileman'], 4); w = fm('~/lab'); sh('app fm2 w31-fileman ~/lab/Musicas'); s = wait(lambda s: len(s.wins) == 2); time.sleep(.8); b = s.focus
drag(b.x + 400, b.y - 10, b.x + 900, b.y + 330); time.sleep(.4); b = st().focus; drag(*R(7), b.x + 500, b.y + 300); time.sleep(.6); shot('fm-dois'); key('ret'); ck('arrastar de um programa para outro copia', L + 'ls Musicas capa.jpg', 'capa.jpg\n\nMusicas:\ncapa.jpg')
# "mostrar na pasta", como o Firefox e o Telegram pedem
sh('systemctl --user stop app-fm app-fm2; gdbus call --session -d org.freedesktop.FileManager1 -o /org/freedesktop/FileManager1 -m org.freedesktop.FileManager1.ShowItems "[\'file:///home/dev/lab/leia-me.txt\']" ""'); s = wait(lambda s: s['w31-fileman'], 4); time.sleep(1); key('ctrl-c'); time.sleep(.3); check('mostrar na pasta (FileManager1)', s['w31-fileman'] and sh('wl-paste -n') == '/home/dev/lab/leia-me.txt', s); shot('fm-mostrar'); key('alt-f4')
sh('systemctl --user stop app-fm app-fm2; rm -rf ~/lab ~/.config/w31/fileman.ini; rm -f ~/.config/gtk-3.0/bookmarks; mv ~/bm.bak ~/.config/gtk-3.0/bookmarks 2>/dev/null'); finish()
