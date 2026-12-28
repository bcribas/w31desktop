# OBS gravando a tela pelo nosso seletor: tamanho, quadros que mudam e imagem igual a da tela. Duas rodadas, para pegar queda ao encerrar.
from lib import *
from PIL import Image, ImageChops, ImageStat
import base64
sh('''killapps; systemctl --user restart xdg-desktop-portal-wlr xdg-desktop-portal; w31ctl desktop 1; w31ctl win-minimize $(idof w31-progman); systemctl --user -q is-active app-obs && systemctl --user kill -s KILL app-obs; rm -f ~/20*.mp4
O=~/.config/obs-studio; rm -rf $O; mkdir -p $O/basic/scenes $O/basic/profiles/T # um OBS novo, com uma cena so: a tela inteira
printf '[General]\nFirstRun=true\n[Basic]\nProfile=T\nProfileDir=T\nSceneCollection=T\nSceneCollectionFile=T\n' | tee $O/user.ini > $O/global.ini
printf '[General]\nName=T\n[Video]\nBaseCX=1600\nBaseCY=1000\nOutputCX=1600\nOutputCY=1000\n' > $O/basic/profiles/T/basic.ini
cat > $O/basic/scenes/T.json <<'E'
{"name":"T","current_scene":"S","current_program_scene":"S","scene_order":[{"name":"S"}],"sources":[
{"id":"scene","versioned_id":"scene","name":"S","settings":{"id_counter":1,"items":[{"name":"Tela","id":1,"visible":true,"pos":{"x":0.0,"y":0.0},"scale":{"x":1.0,"y":1.0}}]}},
{"id":"pipewire-screen-capture-source","versioned_id":"pipewire-screen-capture-source","name":"Tela","settings":{"ShowCursor":true}}]}
E
app rel foot sh -c "while :; do date +%N; sleep .03; done"; waitwin 1; w31ctl win-at $(idof foot) 60 560 600 380''')
since = sh('date +%s').strip()
for n in (1, 2):
    sh('rm -rf ~/.config/obs-studio/.sentinel; app obs obs --collection T --profile T --scene S --startrecording --disable-shutdown-check --disable-updater')
    s = wait(lambda s: s['w31-share'] and s['w31-share'].w, 15); check(f'#{n} OBS abre o nosso seletor', s['w31-share'], s)
    if not s['w31-share']: shot('obs-sem-seletor'); break
    time.sleep(.3); key('ret'); time.sleep(3); o = next((w for w in st().wins if 'obs' in w.app.lower()), None)
    if o: sh(f'w31ctl win-at {o.id} 700 60 860 640')
    time.sleep(6); shot('obs-tela'); click(1441, 534); time.sleep(1.5); shot('obs-parado'); t = time.time(); sh('systemctl --user kill -s INT app-obs; for i in $(seq 40); do systemctl --user -q is-active app-obs || break; sleep .25; done'); t = time.time() - t; check(f'#{n} OBS fecha sem travar', t < 8, f'{t:.1f}s')
    f = sh('ls -t ~/20*.mp4 | head -1').strip(); i = sh(f'ffprobe -v error -select_streams v -show_entries stream=width,height,avg_frame_rate:format=duration -of csv=p=0 "{f}"').split()
    m = sh(f'ffmpeg -v info -sseof -4 -i "{f}" -vf mpdecimate -f null - 2>&1 | grep -oE "frame= *[0-9]+" | tail -1; ffmpeg -v error -y -sseof -1 -i "{f}" -frames:v 1 ~/q.png; base64 -w0 ~/q.png | wc -c').split()
    print('  ', f, i, m); check(f'#{n} video com o tamanho da tela', i and i[0].startswith('1600,1000'), i)
    q = [int(x) for x in m if x.isdigit()]; check(f'#{n} imagem em movimento (>= 40 quadros diferentes em 4 s)', q and q[0] >= 40, m)
    open(ROOT + '/tests/out/obs-quadro.png', 'wb').write(base64.b64decode(sh('base64 -w0 ~/q.png')))
    a, b = (Image.open(ROOT + f'/tests/out/{x}.png').convert('RGB').resize((400, 250)) for x in ('obs-tela', 'obs-quadro'))
    box = (0, 0, 170, 130); d = sum(ImageStat.Stat(ImageChops.difference(a.crop(box), b.crop(box))).mean) / 3 # area sem o relogio nem a previa do proprio OBS
    check(f'#{n} quadro igual a tela', d < 12, f'{d:.1f}'); print(f'   diferenca media {d:.1f}/255')
c = sh(f'coredumpctl list --no-pager --since @{since} 2>/dev/null | grep -vc TIME').strip(); check('nada caiu', c in ('', '0'), sh('coredumpctl list --no-pager | tail -3'))
sh('rm -f ~/20*.mp4 ~/q.png'); finish()
