# Volume e brilho: a barrinha com a porcentagem, o som, as teclas, a roda do mouse, com a tela trancada e sem a barra no ar
# limite: 240 segundos
from lib import *
import threading
OSD = (690, 856, 910, 906); BOX = (739, 880, 903, 899); NAVY = (0, 0, 128); GRAY = (128, 128, 128); TEAL = (0, 128, 128)
def raw(): return sh('wpctl get-volume @DEFAULT_AUDIO_SINK@')
def vol(): return round(float(raw().split()[1]) * 100)
def shown(im=None): return count(im or grab(), TEAL, OSD) < 200
def full(im, cor=NAVY): # ate onde vai a barra, em %, por uma linha acima dos numeros
    return round(100 * sum(im.getpixel((x, 884)) == cor for x in range(BOX[0], BOX[2])) / (BOX[2] - BOX[0]))
def later(t, *k): threading.Timer(t, lambda: key(*k)).start()
FAKE = r'''echo 500 > ~/brilho; cat > ~/brightnessctl <<'FIM'
#!/bin/bash
echo "$*" >> ~/brilho.log; v=$(cat ~/brilho); a=("$@")
for ((i = 0; i < $#; i++)); do [ "${a[i]}" = set ] && { x=${a[i+1]}; case $x in *%+) v=$((v + ${x%\%+} * 10)) ;; *%-) v=$((v - ${x%\%-} * 10)) ;; *) v=$x ;; esac; echo $v > ~/brilho; }; done
echo "intel_backlight,backlight,$v,$((v / 10))%,1000"
FIM
chmod +x ~/brightnessctl; sudo cp ~/brightnessctl /usr/local/bin/brightnessctl; rm -f ~/brilho.log'''
backup(); sh('rm -f ~/.config/w31/{sounds,bar,wm}.ini; w31ctl reload; w31ctl desktop 1; killapps; w31ctl win-minimize $(idof w31-progman); pactl load-module module-null-sink sink_name=ouvido >/dev/null; pactl set-default-sink ouvido; pactl set-sink-volume ouvido 50%; pactl set-sink-mute ouvido 0; sleep .6'); move(400, 500)
until(bar, 10)
def firme(): # o PipeWire ainda repoe o volume guardado de uma saida recem-criada, por cima do que se pediu
    sh('pactl set-default-sink ouvido; pactl set-sink-volume ouvido 50%'); time.sleep(1); return 'ouvido' in sh('pactl get-default-sink') and vol() == 50
until(firme, 15); time.sleep(1.8)
try:
    check('comeca sem nada na tela', not shown())
    key('volumeup'); until(shown, 2); time.sleep(.2); im = grab(); shot('osd-volume'); check('aumentar: 55%, e a barrinha mostra', vol() == 55 and abs(full(im) - 55) <= 3, (vol(), full(im)))
    check('some sozinha', until(lambda: not shown(), 3))
    later(.5, 'volumedown'); h = heard('sleep 1.2', 1.8); check('diminuir: 50%, com o som', vol() == 50 and h == ['tick.wav'], (vol(), h))
    for _ in range(5): qmp.key('volumeup', True); qmp.key('volumeup', False)
    time.sleep(1); im = grab(); check('cinco toques seguidos somam', vol() == 75 and abs(full(im) - 75) <= 3, (vol(), full(im)))
    sh('app a foot; waitwin 1; w31ctl win-at $(idof foot) 500 600 600 380; w31ctl progman; sleep .5; w31ctl volume up; sleep .5'); s0 = st().focus; check('por cima das janelas', full(grab()) > 60, full(grab())); click(800, 895); s = wait(lambda s: s.focus and s.focus.app == 'foot'); check('mas o clique passa para a janela de baixo', (not s0 or s0.app != 'foot') and s.focus.app == 'foot', (s0, s))
    sh('killapps; w31ctl win-minimize $(idof w31-progman); pactl set-sink-volume ouvido 50%'); time.sleep(1.2)
    later(.5, 'audiomute'); h = heard('sleep 1.2', 1.8); im = grab(); shot('osd-mudo'); check('mudo: mostra em cinza, calado', shown(im) and full(im, GRAY) > 40 and full(im) < 3 and h == [] and 'MUTED' in raw(), (full(im, GRAY), h, raw())); key('audiomute'); time.sleep(.6); check('e volta', 'MUTED' not in raw())
    sh('pactl set-sink-volume ouvido 98%'); key('volumeup'); time.sleep(.7); check('nao passa de 100%', vol() == 100, vol()); sh('pactl set-sink-volume ouvido 3%'); key('volumedown'); time.sleep(.7); check('nem de zero', vol() == 0 and full(grab()) <= 1, vol())
    sh('pactl set-sink-volume ouvido 50%'); time.sleep(1.8); b = bar(); move(b[0] + 200, b[1] + 10); v = vol(); qmp.btn(True, 'wheel-up'); qmp.btn(False, 'wheel-up'); time.sleep(.7); check('a roda do mouse na barra tambem', vol() == v + 5 and shown(), (v, vol())); move(400, 500)
    # um comando de volume que uma versao antiga gravou numa tecla escolhida pela pessoa
    sh("printf '[keys]\\nSuper+F6 = exec wpctl set-volume -l 1.0 @DEFAULT_AUDIO_SINK@ 5%%+\\n' > ~/.config/w31/wm.ini; w31ctl reload; pactl set-sink-volume ouvido 40%"); time.sleep(1.8); key('meta_l-f6'); time.sleep(.6); check('atalho gravado por uma versao antiga ganha a barrinha', vol() == 45 and shown(), (vol(), cfg('wm.ini')))
    sh("printf '[events]\\nvolume = none\\n' > ~/.config/w31/sounds.ini"); h = heard('w31ctl volume up; sleep .6', 1.2); check('da para calar no Painel', h == [], h); sh('rm -f ~/.config/w31/sounds.ini')
    # brilho: a VM nao tem tela com brilho; o brightnessctl daqui responde como o de verdade
    sh(FAKE); time.sleep(1.6)
    h = heard('w31ctl brightness up; sleep .8', 1.2); im = grab(); shot('osd-brilho'); v = sh('cat ~/brilho').strip(); check('brilho: 55%, com a barrinha e sem som', v == '550' and abs(full(im) - 55) <= 3 and h == [], (v, full(im), h))
    sh('for i in 1 2 3; do w31ctl brightness down; done; sleep .9'); v = sh('cat ~/brilho').strip(); check('descer de novo, tres de uma vez', v == '400', v)
    sh('echo 30 > ~/brilho; w31ctl brightness down; sleep .6'); a = sh('cat ~/brilho').strip(); sh('w31ctl brightness down; sleep .6'); check('nunca apaga a tela: para em 1%', a == '10' and sh('cat ~/brilho').strip() == '10' and ' set 0' not in sh('cat ~/brilho.log'), (a, sh('cat ~/brilho.log')))
    sh('echo 980 > ~/brilho; w31ctl brightness up; sleep .6'); v = sh('cat ~/brilho').strip(); check('nem passa de 100%', v == '1000', v)
    sh('sudo rm -f /usr/local/bin/brightnessctl; sleep 1.8; w31ctl brightness up; sleep .6'); check('computador sem esse controle: nada aparece, nada quebra', not shown() and sh('pgrep -xc w31-bar').strip() == '1')
    # tela trancada, e sem a barra
    PW = 'teste31'; sh(f"echo dev:{PW} | sudo chpasswd 2>/dev/null; pactl set-sink-volume ouvido 50%; w31-lock >/dev/null 2>&1"); time.sleep(1); key('volumeup'); time.sleep(.7); check('trancado: as teclas de volume continuam', vol() == 55 and sh('pgrep -x swaylock').strip(), vol()); key(*PW, 'ret'); until(lambda: not sh('pgrep -x swaylock').strip(), 5)
    sh('pkill -x w31-bar; sleep .15; w31ctl volume up; sleep .5'); check('sem a barra no ar, o volume muda do mesmo jeito', vol() == 60, vol()); time.sleep(2)
    sh('app velha w31ctl subscribe; sleep .3; pkill -x w31-bar; sleep .15; w31ctl volume up; sleep .5'); check('nem se quem escuta for uma barra antiga ou um script', vol() == 65, vol()); time.sleep(2); n = vol(); key('volumeup'); time.sleep(.8); check('e com a barra de volta nao muda em dobro', vol() == n + 5 and shown(), (n, vol()))
finally:
    sh('sudo rm -f /usr/local/bin/brightnessctl; rm -f ~/brightnessctl ~/brilho ~/brilho.log; pactl unload-module module-null-sink; killapps'); restore()
finish()
