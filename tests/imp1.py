# Trazer icones e sons do Windows 3.1 (aqui, arquivos fabricados pelo teste): dialogo, efeito na tela, icone de um programa, voltar atras
from lib import *
P13, P11, P9 = (255, 0, 255), (255, 255, 0), (255, 0, 0) # cores dos icones de CONTROL, WINFILE e do primeiro do PROGMAN
backup(); sh('rm -f ~/.config/w31/{icons,sounds,progman}.ini; rm -rf ~/.local/share/w31/win31 ~/micro; python3 ~/w31/tests/unit/winfiles.py ~/micro; w31ctl desktop 1; killapps; pkill -x w31-progman; sleep 2.5; w31ctl win-focus $(idof w31-progman)'); move(1500, 950); time.sleep(.4)
a = grab(); check('antes: os nossos', count(a, P13) < 300, count(a, P13))
w = ctl('icons'); check('abre', w and w.title == 'Icons', w); shot('icones'); key('alt-3'); time.sleep(.7); d = st().focus; check('Trazer do Windows 3.1', d and d.title == 'Bring from Windows 3.1', st()); shot('trazer')
key('alt-f'); time.sleep(.7); key('ctrl-a'); typ('/home/dev/micro'); shot('trazer-pasta'); key('ret'); time.sleep(.4)
if st().focus and st().focus.title == 'Windows 3.1 Folder': key('ret')
check('achou', until(lambda: 'CLOCK.EXE' in sh('ls ~/.local/share/w31/win31 2>/dev/null'), 8), sh('ls ~/.local/share/w31/win31')); time.sleep(.8); shot('trazer-achou')
key('ret'); time.sleep(1.5); c = cfg('icons.ini'); s = cfg('sounds.ini'); check('icones equivalentes', all(f'{k} = /home/dev/.local/share/w31/win31/{v},0' in c for k, v in (('w31-progman', 'PROGMAN.EXE'), ('w31-fileman', 'WINFILE.EXE'), ('w31-control', 'CONTROL.EXE'), ('w31-mines', 'WINMINE.EXE'))), c)
check('sons equivalentes', 'start = /home/dev/.local/share/w31/win31/TADA.WAV' in s and 'stop = /home/dev/.local/share/w31/win31/CHORD.WAV' in s and 'exit = farewell.wav' in s, s); check('tocam', (h := heard('w31-sound start')) == ['TADA.WAV'], h)
shot('icones-31'); sh('killapps; w31ctl win-focus $(idof w31-progman)'); time.sleep(.6); a = grab(); shot('progman-31'); check('o Gerenciador de Programas ja mostra', count(a, P13) > 800 and count(a, P11) > 800, (count(a, P13), count(a, P11)))
sh('w31ctl win-minimize $(idof w31-progman)'); time.sleep(.6); check('e o icone dele minimizado', count(grab(), P9, (0, 900, 1600, 1000)) > 800, count(grab(), P9, (0, 900, 1600, 1000))); sh('w31ctl win-restore $(idof w31-progman)'); time.sleep(.4)
# trocar um so, escolhendo da colecao
w = ctl('icons'); key('alt-c'); time.sleep(1); shot('mudar-icone'); d = st().focus; check('Mudar Icone', d and d.title == 'Change Icon', st()); key('esc'); time.sleep(.3)
key('alt-w'); time.sleep(.5); key('ret'); time.sleep(.3); key('alt-y') if named('Icons') and st().focus.title != 'Icons' else None; time.sleep(1); c = cfg('icons.ini'); check('Todos do W31: volta tudo', 'win31' not in c, c); key('esc'); sh('killapps; w31ctl win-focus $(idof w31-progman)'); time.sleep(.6); check('na tela tambem', count(grab(), P13) < 300, count(grab(), P13))
restore(); sh('rm -rf ~/micro ~/.local/share/w31/win31; pkill -x w31-progman'); time.sleep(1.5); finish()
