# A pasta ~/.config/w31 inteira trocada com a sessao aberta (backup restaurado, dotfiles): os programas passam a seguir a nova
from lib import *
ours = lambda: 'handle-power-key' in sh('systemd-inhibit --list --no-pager --no-legend')
TEAL = (0, 128, 128); BLUE = (0, 0, 192)
def corner(): return grab().getpixel((1200, 500))
def pixel(rgb, t=5): return until(lambda: count(grab(), rgb, (0, 24, 860, 620)) > 5000, t)
backup(); sh('rm -f ~/.config/w31/{power,colors,bar}.ini; w31ctl desktop 1; killapps; w31ctl win-restore $(idof w31-progman); w31ctl win-focus $(idof w31-progman); sleep .6'); move(1500, 950)
check('ponto de partida', until(ours, 5) and count(grab(), BLUE) == 0)
sh('rm -rf ~/w31novo; cp -a ~/.config/w31 ~/w31novo; printf "power-button = off\\n" > ~/w31novo/power.ini; printf "[colors]\\nwindow = 0000C0\\n" > ~/w31novo/colors.ini; mv ~/.config/w31 ~/w31velho; sleep 1.5; mv ~/w31novo ~/.config/w31')
check('o que veio na pasta nova ja vale', until(lambda: not ours(), 6)); check('tambem as cores', pixel(BLUE), 0); shot('conf-nova')
sh('printf "power-button = ask\\n" > ~/.config/w31/power.ini'); check('mudancas na pasta nova sao vistas', until(ours, 5))
sh('cp -a ~/.config/w31 ~/w31novo; rm -rf ~/.config/w31; mv ~/w31novo ~/.config/w31; sleep 1.5; printf "power-button = off\\n" > ~/.config/w31/power.ini'); check('apagada e refeita', until(lambda: not ours(), 6))
sh('rm -f ~/.config/w31/{power,colors}.ini'); check('sem os arquivos: volta ao padrao', until(ours, 5) and until(lambda: count(grab(), BLUE) == 0, 4)); check('a pasta antiga nao foi tocada', 'power-button' not in sh('cat ~/w31velho/power.ini 2>/dev/null'))
restore(); sh('rm -rf ~/w31velho ~/w31novo'); finish()
