# Gerenciador de Arquivos: copiar, conflitos, desfazer, area de transferencia, lixeira, renomear, criar, cancelar
from lib import *
from fmshots import SETUP
if __name__ == "__main__": sh(SETUP + "w31ctl desktop 1; killapps")
def typ(t):
    for c in t: key({' ': 'spc', '-': 'minus', '/': 'slash', '.': 'dot', '~': 'shift-grave_accent', '*': 'shift-8', ':': 'shift-semicolon', '_': 'shift-minus'}.get(c, c if not c.isupper() else 'shift-' + c.lower()))
def fm(arg=''):
    global w
    sh('systemctl --user stop app-fm; app fm w31-fileman ' + arg); w = wait(lambda s: s['w31-fileman'] and s['w31-fileman'].w, 8)['w31-fileman']; time.sleep(1); return w
def until(cmd, want, t=5): # o comando na VM passa a responder isso
    e = time.time() + t
    while True:
        r = sh(cmd).strip()
        if r == want or time.time() > e: return r == want, r
        time.sleep(.15)
def ck(name, cmd, want, t=5): ok, r = until(cmd, want, t); check(name, ok, repr(r))
def go(p): key('ctrl-l'); time.sleep(.3); typ(p); key('ret'); time.sleep(.6)
def names(): key('ctrl-a', 'alt-e', 'h'); time.sleep(.3); r = [l.split('/')[-1] for l in sh('wl-paste -n').split('\n')]; key('esc'); return r
if __name__ == '__main__':
    fm('~/lab'); L = 'cd ~/lab; '
    s = wait(lambda s: s['w31-fileman'] and '~/lab' in s['w31-fileman'].title, 5); check('abre na pasta pedida', '~/lab' in s['w31-fileman'].title, s['w31-fileman'].title)
    typ('leia'); key('f8'); time.sleep(.3); typ('Vazia'); key('ret'); ck('copiar para (F8)', L + 'cat Vazia/leia-me.txt', 'ola mundo')
    key('f8'); time.sleep(.3); typ('Vazia'); key('ret'); time.sleep(.8); shot('fm-conflito'); check('conflito pergunta', len(st().wins) == 2, st()); key('ret'); ck('renomear no conflito', L + 'ls Vazia', 'leia-me (2).txt\nleia-me.txt')
    sh(L + 'echo novo > leia-me.txt'); time.sleep(.5); key('f8'); time.sleep(.3); typ('Vazia'); key('ret'); time.sleep(.8); key('alt-r'); ck('substituir no conflito', L + 'cat Vazia/leia-me.txt', 'novo')
    key('ctrl-z'); ck('desfazer a copia', L + 'ls Vazia', 'leia-me.txt')
    typ('prog'); key('ctrl-c'); time.sleep(.3); t = sh('wl-paste -l'); check('area de transferencia como a do Nautilus', 'x-special/gnome-copied-files' in t and 'text/uri-list' in t and sh('wl-paste -n -t x-special/gnome-copied-files') == 'copy\nfile:///home/dev/lab/programa.c', t)
    go('Vazia'); key('ctrl-v'); ck('colar', L + 'ls Vazia', 'leia-me.txt\nprograma.c')
    key('ctrl-v'); time.sleep(.8); key('alt-s'); time.sleep(.4); check('pular no conflito', sh(L + 'ls Vazia').split() == ['leia-me.txt', 'programa.c'])
    typ('prog'); key('ctrl-x'); go('../Musicas'); key('ctrl-v'); ck('recortar e colar move', L + 'ls Vazia Musicas', 'Musicas:\nprograma.c\n\nVazia:\nleia-me.txt'); check('recortado sai da area de transferencia', 'copied-files' not in sh('wl-paste -l'), sh('wl-paste -l'))
    key('ctrl-z'); ck('desfazer o mover', L + 'ls Vazia Musicas', 'Musicas:\n\nVazia:\nleia-me.txt\nprograma.c')
    sh('printf "copy\nfile:///home/dev/lab/capa.jpg" | wl-copy -t x-special/gnome-copied-files >/dev/null 2>&1'); time.sleep(.3); key('ctrl-v'); ck('colar o que outro programa copiou', L + 'ls Musicas', 'capa.jpg')
    go('..'); typ('script'); key('delete'); ck('excluir vai para a lixeira', L + 'ls script.sh 2>/dev/null; ls ~/.local/share/Trash/files | grep script', 'script.sh'); key('ctrl-z'); ck('desfazer traz da lixeira', L + 'ls script.sh; ls ~/.local/share/Trash/files | grep script', 'script.sh')
    typ('dados'); key('shift-delete'); time.sleep(.4); shot('fm-apagar'); check('apagar de vez pergunta', len(st().wins) == 2 and sh(L + 'ls dados.bin').strip() == 'dados.bin'); key('ret'); ck('apagar de vez', L + 'ls dados.bin 2>/dev/null; ls ~/.local/share/Trash/files | grep dados', '')
    typ('binar'); key('f2'); time.sleep(.3); typ('Outro nome'); key('ret'); ck('renomear (F2)', L + 'ls | grep -i -e outro -e binario', 'Outro nome'); key('alt-ret'); time.sleep(.6); s = st(); check('o renomeado fica escolhido', s.wins[-1].title == 'Properties for Outro nome', s); shot('fm-props'); key('esc'); key('ctrl-z'); ck('desfazer o renomear', L + 'ls | grep -i -e outro -e binario', 'binario')
    key('ctrl-shift-n'); time.sleep(.3); typ('Nova'); key('ret'); ck('criar pasta', L + '[ -d Nova ] && echo ok', 'ok')
    go('Projetos/site'); key('ctrl-s'); time.sleep(.3); key('ctrl-a'); typ('pagina1*'); key('ret', 'esc', 'f2'); time.sleep(.4); typ('pagina'); key('tab'); typ('p'); time.sleep(.2); shot('fm-lote'); key('ret')
    ck('renomear em lote', L + 'cd Projetos/site; echo $(ls | grep -v pagina)', 'p10.html p11.html p12.html p13.html p14.html p15.html p16.html p17.html p18.html p19.html p1.html'); key('ctrl-z'); ck('desfazer o lote', L + 'ls Projetos/site | grep -c pagina', '40')
    go('../..'); typ('Proj'); key('f7'); time.sleep(.3); typ('Projetos/w31'); key('ret'); time.sleep(.7); check('pasta nao entra nela mesma', len(st().wins) == 2 and sh(L + 'ls Projetos').split() == ['site', 'w31'], st()); key('alt-s'); time.sleep(.3)
    key('home'); typ('Proj'); key('f8'); time.sleep(.3); typ('Nova'); key('ret'); ck('copiar arvore', L + 'diff -r Projetos Nova/Projetos && echo igual', 'igual')
    sh(L + 'echo a > Nova/Projetos/site/pagina1.html; rm Nova/Projetos/site/pagina2.html'); key('f8'); time.sleep(.3); typ('Nova'); key('ret'); time.sleep(.7); shot('fm-juntar'); key('alt-a'); time.sleep(.7); key('alt-a'); ck('juntar pastas e substituir todos', L + 'diff -r Projetos Nova/Projetos && echo igual', 'igual')
    # copia longa: progresso e cancelar
    sh('mkdir -p ~/lab/muitos /dev/shm/dst; cd ~/lab/muitos; python3 -c "for i in range(30000): open(str(i),\'w\').write(\'x\'*2000)"'); time.sleep(.8); key('home'); typ('muitos'); key('f8'); time.sleep(.3); typ('/dev/shm/dst'); qmp.key('ret', True); qmp.key('ret', False); time.sleep(.75); shot('fm-progresso'); s = st(); key('esc'); check('progresso aparece', len(s.wins) == 2, s)
    s = wait(lambda s: len(s.wins) == 1); n = int(sh('ls /dev/shm/dst/muitos | wc -l')); time.sleep(.3); check('cancelar para na hora', len(s.wins) == 1 and 0 < n < 30000 and n == int(sh('ls /dev/shm/dst/muitos | wc -l')), (n, s)); check('nenhum arquivo pela metade', sh('find /dev/shm/dst -type f ! -size 2000c').strip() == ''); sh('rm -rf /dev/shm/dst ~/lab/muitos')
    key('alt-f4'); s = wait(lambda s: not s['w31-fileman'], 4); check('fecha', not s['w31-fileman'], s); sh('rm -rf ~/lab'); finish()
