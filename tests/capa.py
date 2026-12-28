# A foto de capa dos READMEs, refeita com o desktop de hoje: tests/capa.py -> docs/img/w31-en.png e w31-pt.png. Nao e' uma suite.
import sys; sys.argv[0] = 'pm-capa.py' # enxerga o Gerenciador de Programas
from lib import *
from fmshots import SETUP
EN = 'for x in Fotos:Photos Musicas:Songs Projetos:Projects Vazia:Empty leia-me.txt:readme.txt capa.jpg:cover.jpg programa.c:program.c dados.bin:data.bin fotos.zip:photos.zip; do mv ${x%:*} ${x#*:}; done; mv Rel*.odt "March report.odt"; '
def session(lang): sh((f'echo {lang} > ~/w31-lingua' if lang else 'rm -f ~/w31-lingua') + '; bash ~/w31/tests/guest-session.sh >/dev/null 2>&1')
backup()
try:
    for l, lang in (('en', ''), ('pt', 'pt_BR.UTF-8')):
        sh('killapps; rm -f ~/.config/w31/{progman,icons,bar,wm,colors,saver}*'); session(lang); until(lambda: st()['w31-progman'], 8)
        sh(SETUP + 'rm -f planilha.ods musica.mp3 filme.mkv binario script.sh atalho; ' + ('' if lang else EN) + '''w31ctl win-at $(idof w31-progman) 40 60 800 470
app fm w31-fileman ~/lab; sleep 2; w31ctl win-at $(idof w31-fileman) 330 380 900 540; app ed foot -T Terminal; sleep 1; w31ctl win-minimize $(idof foot)
app mi w31-mines; sleep 1; w31ctl win-at $(idof w31-mines) 1330 90 1 1; app ctl w31-control; sleep 1.5''')
        w = st()['w31-control']; sh(f'w31ctl win-at {w.id} 800 130 {w.w} {w.h}'); move(1500, 960); time.sleep(1); im = grab()
        im.quantize(64).save(ROOT + f'/docs/img/w31-{l}.png', optimize=True); print(l, st())
finally: sh('killapps; rm -rf ~/lab'); restore(); session('')
