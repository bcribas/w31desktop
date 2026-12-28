# Senhas do gpg e do ssh: lembradas ate o fim da sessao, e esquecidas com ela.
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0])
from lib import *
# uma janela de senha de mentira: responde e anota que perguntaram
sh(r'''rm -rf ~/gpgbak; [ -d ~/.gnupg ] && mv ~/.gnupg ~/gpgbak; mkdir -m 700 ~/.gnupg; rm -f ~/perguntas ~/segredo*
cat > ~/pin <<'X'
#!/bin/bash
echo "OK pronto"
while read -r c r; do case $c in GETPIN) echo x >> ~/perguntas; echo "D senha123"; echo OK;; GETINFO) echo "D $$"; echo OK;; BYE) echo OK; exit;; *) echo OK;; esac; done
X
chmod +x ~/pin; systemctl --user set-environment PINENTRY_BINARY=$HOME/pin; systemctl --user stop w31-gpg.service; echo conteudo > ~/segredo; date +%s > ~/hora0; cat /proc/uptime | cut -d. -f1 > ~/up0''')
def abre(): return sh('export PINENTRY_BINARY=$HOME/pin; gpg --batch --yes -d ~/segredo.gpg 2>/dev/null').strip()
def perguntas(): return int(sh('wc -l < ~/perguntas 2>/dev/null || echo 0').strip() or 0)
def adianta(s): sh(f'sudo systemctl stop chronyd 2>/dev/null; sudo date -s "@$(( $(date +%s) + {s} ))" >/dev/null')
check('o agente da sessao esta de plantao', sh('systemctl --user is-active w31-gpg.socket').strip() == 'active', sh('systemctl --user status w31-gpg.socket --no-pager'))
sh('gpg --yes -c ~/segredo 2>~/gpg.err'); a = perguntas(); r = abre(); b = perguntas(); check('abrir o arquivo que acabou de cifrar nao pergunta de novo', r == 'conteudo' and a >= 1 and b == a, (r, a, b, sh('cat ~/gpg.err')))
for nome, s in (('11 minutos', 660), ('3 horas', 10800), ('2 dias', 172800)): adianta(s); r = abre(); c = perguntas(); check(f'{nome} depois ainda lembra', r == 'conteudo' and c == b, (r, b, c))
sh('systemctl --user stop w31-session.target; sleep .5'); check('no fim da sessao, esquece: o agente sai', not sh('pgrep -u dev -x gpg-agent; ls $XDG_RUNTIME_DIR/gnupg/S.gpg-agent 2>/dev/null').strip()); r = abre(); d = perguntas(); check('e a senha e\' pedida outra vez', r == 'conteudo' and d == b + 1, (r, b, d))
# com um agente ja no ar (deixado pelo GNOME), a sessao poe o dela no lugar
check('ha um agente avulso', sh('pgrep -u dev -x gpg-agent').strip()); sh('systemctl --user start w31-session.target; sleep .5'); abre(); e = perguntas(); adianta(660); r = abre(); f = perguntas(); check('um agente que ja estava no ar da lugar ao da sessao', r == 'conteudo' and f == e and 'default-cache-ttl 34560000' in sh('pgrep -af gpg-agent'), (e, f, sh('pgrep -af gpg-agent')))
# quem escolheu um prazo fica com o dele
sh('echo "default-cache-ttl 60" > ~/.gnupg/gpg-agent.conf; systemctl --user stop w31-gpg.service'); abre(); g = perguntas(); adianta(120); abre(); h = perguntas(); check('um prazo escolhido em gpg-agent.conf e\' respeitado', h == g + 1, (g, h))
# ---- a janela de senha de verdade, para quem nao tem terminal (Emacs, Gerenciador de Arquivos): no GNOME quem a desenha e' o gnome-shell; aqui, o gcr3
sh('rm -f ~/.gnupg/gpg-agent.conf ~/segredo.txt; systemctl --user unset-environment PINENTRY_BINARY; systemctl --user stop w31-gpg.service; app g sh -c "gpg --batch --yes -d ~/segredo.gpg > ~/segredo.txt"')
j = until(lambda: st()['gcr-prompter'], 10); check('sem terminal, abre a janela de senha', j and st().focus.app == 'gcr-prompter', st()); shot('senha')
typ('senha123'); key('ret'); check('e a senha abre o arquivo', until(lambda: sh('cat ~/segredo.txt').strip() == 'conteudo', 8), sh('journalctl --user -u app-g --no-pager -o cat | tail -4')); check('a janela some', until(lambda: not st()['gcr-prompter'], 5))
# ---- ssh
s = sh('tr "\\0" "\\n" < /proc/$(pgrep -x w31-progman)/environ | grep ^SSH_AUTH_SOCK=').strip(); check('os programas da sessao sabem do agente de chaves SSH', s.endswith('/gcr/ssh') or not sh('systemctl --user show-environment | grep SSH_AUTH').strip(), s)
sh('''sudo date -s "@$(( $(cat ~/hora0) + $(cut -d. -f1 /proc/uptime) - $(cat ~/up0) ))" >/dev/null; sudo systemctl start chronyd 2>/dev/null; systemctl --user stop w31-gpg.service; systemctl --user unset-environment PINENTRY_BINARY; rm -rf ~/.gnupg ~/segredo* ~/pin ~/perguntas; [ -d ~/gpgbak ] && mv ~/gpgbak ~/.gnupg'''); finish()
