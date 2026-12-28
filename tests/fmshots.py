# Gerenciador de Arquivos: prepara uma pasta e fotografa as visoes e os dialogos em tests/out/fm/
from lib import *
import os
os.makedirs('tests/out/fm', exist_ok=True)
SETUP = r'''
rm -rf ~/lab ~/.config/w31/fileman.ini ~/.local/share/Trash; mkdir -p ~/lab/{Fotos,Musicas,Projetos/{w31/src,site},Vazia} ~/lab/Projetos/w31/src/common; cd ~/lab
for i in 1 2 3 4 5 6; do convert -size 400x300 plasma:red-blue Fotos/foto$i.jpg; done; convert -size 200x400 gradient:yellow-green Fotos/alto.png
echo 'ola mundo' > leia-me.txt; echo 'int main(void) { return 0; }' > programa.c; printf '#!/bin/sh\necho oi > ~/lab/rodou\n' > script.sh; chmod +x script.sh; cp /usr/bin/true binario
head -c 3000000 /dev/urandom > dados.bin; touch "Relatório de março.odt" planilha.ods musica.mp3 filme.mkv; ln -s Fotos atalho; echo x > .oculto; (cd Fotos && bsdtar -a -cf ../fotos.zip foto1.jpg foto2.jpg)
cp ~/lab/Fotos/foto1.jpg capa.jpg; for i in $(seq 40); do echo $i > Projetos/site/pagina$i.html; done
'''
if __name__ == '__main__':
    sh(SETUP + 'w31ctl desktop 1; killapps')
    def snap(n): time.sleep(.5); shot('fm/' + n)
    sh('systemctl --user stop app-fm; app fm w31-fileman'); w = wait(lambda s: s['w31-fileman'] and s['w31-fileman'].w, 8)['w31-fileman']; time.sleep(1.2); snap('01-inicio')
    sh('systemctl --user stop app-fm; app fm env LANG=pt_BR.UTF-8 LC_ALL= w31-fileman ~/lab'); time.sleep(1.5); snap('02-lab')
    key('ctrl-2'); snap('03-detalhes'); key('ctrl-3'); snap('04-icones')
    key('end'); snap('05-fim'); key('f1'); snap('06-teclas'); key('ret')
    for n, k in (('07-menu-arquivo', 'alt-a'), ('08-menu-disco', 'alt-d'), ('09-menu-exibir', 'alt-x')): key(k); snap(n); key('esc'); key('esc')
    key('ctrl-1'); key('home')
    for n, k in (('10-renomear', 'f2'), ('11-copiar', 'f8'), ('12-props', 'alt-ret'), ('13-procurar', 'ctrl-f'), ('14-ir', 'ctrl-l')): key(k); snap(n); key('esc')
    key('ctrl-a', 'f2'); snap('15-renomear-varios'); key('esc'); key('alt-ret'); snap('16-props-varios'); key('esc')
    finish()
