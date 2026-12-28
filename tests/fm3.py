# Gerenciador de Arquivos: rede (sftp com senha, smb com visitante), pendrive simulado, copiar para a rede e cancelar
from lib import *
import fm1
from fm1 import *
sh(SETUP + r"""w31ctl desktop 1; killapps; gio mount -u sftp://dev@localhost/ 2>/dev/null; gio mount -u smb://localhost/publico 2>/dev/null
rpm -q samba >/dev/null || sudo dnf -yq install samba >/dev/null 2>&1
echo dev:teste31 | sudo chpasswd; echo 'PasswordAuthentication yes' | sudo tee /etc/ssh/sshd_config.d/00-senha.conf >/dev/null; sudo systemctl reload sshd; sed -i '/localhost/d' ~/.ssh/known_hosts 2>/dev/null
sudo mkdir -p /srv/pub; sudo chmod 777 /srv/pub; echo rede | sudo tee /srv/pub/aviso.txt >/dev/null; sudo setenforce 0
printf '[global]\nmap to guest = Bad User\n[publico]\npath=/srv/pub\nguest ok=yes\nwritable=yes\nforce user=dev\n' | sudo tee /etc/samba/smb.conf >/dev/null; sudo systemctl restart smb""")
w = fm('~/lab'); title = lambda: st()['w31-fileman'].title
# sftp
key('alt-d', 'n'); time.sleep(.4)
sh("printf 'sftp://dev@localhost/home/dev/lab' | wl-copy >/dev/null 2>&1"); time.sleep(.2); key('ctrl-v'); time.sleep(.2); shot('fm-conectar'); key('ret'); time.sleep(2.5)
shot('fm-hostkey'); s = st(); n = len(s.wins)
if n == 2 and s.wins[-1].title in ('Disk', 'Disco'): key('ret'); time.sleep(2)
shot('fm-senha'); s = st(); check('pede a senha', s.wins[-1].title == 'Enter Network Password', s); typ('teste31'); key('ret')
s = wait(lambda s: len(s.wins) == 1 and s.wins[0].title.startswith('File Manager - [') and 'localhost' in s.wins[0].title, 6); check('entra na pasta remota', 'localhost' in s.wins[0].title, s); time.sleep(1); shot('fm-sftp')
n = names(); check('lista remota', 'Fotos' in n and 'leia-me.txt' in n, n)
key('home'); typ('leia'); key('f8'); time.sleep(.3); key('ctrl-a'); typ('/dev/shm'); key('ret'); ck('copiar da rede', 'cat /dev/shm/leia-me.txt', 'ola mundo'); sh('rm /dev/shm/leia-me.txt')
sh('head -c 700M /dev/zero > ~/lab/enorme.bin; sudo tc qdisc add dev lo root netem rate 800mbit'); time.sleep(.3); go('~/lab'); key('home'); typ('enorme'); key('f8'); time.sleep(.3); key('ctrl-a'); sh("printf 'sftp://dev@localhost/home/dev/lab/Vazia' | wl-copy >/dev/null 2>&1"); key('ctrl-v', 'ret'); time.sleep(1.3); shot('fm-progresso-rede'); s = st(); check('progresso', len(s.wins) == 2, s); key('esc'); wait(lambda s: len(s.wins) == 1, 6); time.sleep(.5); ck('cancelar nao deixa pedaco', 'ls -A ~/lab/Vazia', ''); sh('rm ~/lab/enorme.bin; sudo tc qdisc del dev lo root')
key('alt-d'); time.sleep(.3); shot('fm-disco'); key('esc'); sh('gio mount -u sftp://dev@localhost/'); time.sleep(.5)
# smb
key('alt-d', 'n'); time.sleep(.4); sh(r"printf '\\\\localhost\\publico' | wl-copy >/dev/null 2>&1"); key('ctrl-v', 'ret'); time.sleep(2.5); shot('fm-smb'); s = st()
if len(s.wins) == 2: key('alt-g'); time.sleep(2)
s = st(); check('smb com barra invertida', 'publico' in s.wins[0].title.lower(), s); n = names(); check('lista smb', n == ['aviso.txt'], n)
# desconectar pelo menu
key('alt-d', 'e'); time.sleep(1.5); shot('fm-ejetar'); s = st(); check('desconectar avisa', len(s.wins) == 2 and 'publico' not in sh('gio mount -l').lower(), s); key('ret'); time.sleep(.5); check('volta para casa', 'publico' not in title(), title())
sh('sudo systemctl stop smb; sudo rm /etc/ssh/sshd_config.d/00-senha.conf; sudo systemctl reload sshd; rm -rf ~/lab; systemctl --user stop app-fm; rm -f ~/.config/w31/fileman.ini; sudo setenforce 1'); finish()
