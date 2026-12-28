# Consumo: parado, escondido ou apagado, o ambiente nao acorda o processador nem refaz a tela. Quem mede tudo, com tabela, e' tests/consumo.py
from consumo import *
# limite: 300 segundos
for c in ('polkit-mate-aut', 'xdg-desktop-por'): NOSSOS.remove(c) # o agente de senha do MATE e o portal GTK acordam 2 vezes por segundo depois do primeiro uso: vem da glycin, a biblioteca de imagens do Fedora
def total(r, *q): return sum(v[1] for c, v in r['gasto'].items() if c in (q or NOSSOS))
def calmo(nome, s=5, quadros=.3, vezes=2, **q): # espera o relogio virar: a virada do minuto e' o unico quadro permitido, e atrapalharia a conta
    falta = 60 - time.time() % 60
    if falta < s + 3: time.sleep(falta + 1.5)
    r = mede(s, q.pop('fazer', None)); o = {k: total(r, k.replace('_', '-')) for k in q}
    check(nome, 0 <= r['quadros'] <= quadros and total(r) <= vezes and all(o[k] <= v for k, v in q.items()), {k: r['gasto'].get(k) for k in NOSSOS if k in r['gasto']} | {'quadros': r['quadros']}); return r
def bateria(ac): sh(f'mkdir -p ~/bateria/BAT0 ~/bateria/AC; cd ~/bateria/BAT0; for x in type=Battery present=1 capacity=71 status={"Charging" if ac else "Discharging"} energy_now=35000000 energy_full=50000000 power_now=9000000; do echo ${{x#*=}} > ${{x%=*}}; done; echo Mains > ../AC/type; echo {ac} > ../AC/online')
def saver(n): sh(f"printf '[saver]\\nname = {n}\\n' > ~/.config/w31/saver.ini; app s w31-saver"); time.sleep(2.5)
def acaba(): sh('w31-saver --stop; systemctl --user stop app-s'); time.sleep(1)
def gestos(on): sh(f"printf '\\n[input]\\ntouchpad-gestures = {on}\\n' >> ~/.config/w31/wm.ini; w31ctl reload"); time.sleep(.6)
corre = "foot sh -c 'while :; do date +%N; sleep .02; done'"
backup(); ms = sh('cat ~/bateria/.ms 2>/dev/null').strip()
try:
    sh('killapps; w31ctl desktop 1; rm -f ~/bateria/.ms'); bateria(0); sh('pkill -x w31-bar'); move(1500, 850); time.sleep(9) # ligar a barra custa; o que se mede e' o depois
    calmo('parado, na bateria', 12, w31_bar=.5, w31_wm=.2)
    sh('rm -rf ~/figs; mkdir ~/figs; for i in 1 2 3; do ffmpeg -v error -y -f lavfi -i testsrc=size=900x700:rate=1 -frames:v 1 ~/figs/f$i.png </dev/null; done; rm -rf ~/.cache/thumbnails; app b w31-fileman ~/figs; waitwin 1; sleep 1'); key('ctrl-3'); until(lambda: sh('ls ~/.cache/thumbnails/normal | wc -l').strip() == '3'); sh('app a foot; waitwin 2'); time.sleep(3); shot('power-miniaturas'); check('miniaturas feitas', sh('ls ~/.cache/thumbnails/normal | wc -l').strip() == '3'); calmo('com programas abertos e miniaturas na tela', w31_bar=.5, w31_wm=.3, w31_fileman=.6)
    sh('notify-send -u critical "fica ate alguem ver"'); time.sleep(7); calmo('com um aviso que nao vence', w31_bar=.5); sh('pkill -x w31-bar'); time.sleep(2)
    key('meta_l'); time.sleep(2.5); calmo('tela de desktops aberta', w31_wm=.5); key('esc'); time.sleep(1)
    ctl('focus', next(w.id for w in st().wins if w.app == 'foot')); r = mede(4, lambda: typ('abc ')); check('digitar nao passa pelo window manager nem pela barra', total(r, 'foot') > 5 and total(r, 'w31-wm', 'w31-bar') < 3, r)
    sh('killapps'); sh(f'app a {corre}\nwaitwin 1'); time.sleep(1); r = mede(4); check('um terminal que nao para, a vista, desenha', r['quadros'] > 5, r['quadros'])
    key('meta_l-2'); time.sleep(1.5); calmo('o mesmo noutro desktop: a tela descansa', 5, 1, 99, river=12, w31_wm=.5); key('meta_l-1'); time.sleep(1)
    sh(f'w31ctl win-minimize {st().wins[0].id}'); time.sleep(1.5); calmo('e minimizado tambem', 5, 1, 99, river=12, w31_wm=.5)
    sh(f'w31ctl win-focus {st().wins[0].id}'); time.sleep(1); tela(False); calmo('com a tela apagada, nada e\' desenhado', 5, .2, 99, river=5, w31_wm=.3, w31_bar=.5); tela(True); sh('killapps')
    saver('blank'); calmo('protetor preto: parado', w31_saver=.4); acaba()
    saver('stars'); b = mede(4); acaba(); bateria(1); saver('stars'); a = mede(4); acaba()
    check('estrelas: na bateria, no maximo 16 quadros por segundo', 5 < b['quadros'] <= 16.5, b['quadros']); check('na tomada, mais', a['quadros'] > b['quadros'] * 1.3, (a['quadros'], b['quadros']))
    pad(); anda = lambda: pad('swipe 1 600 0 1500')
    r = mede(4, anda); check('com os gestos, o window manager le o touchpad', total(r, 'w31-wm') > 5, r)
    gestos(0); r = mede(4, anda); check('sem os gestos, nem abre', total(r, 'w31-wm') < 2 and total(r, 'river') > 5, r)
    gestos(1); sh('app a foot; waitwin 1'); time.sleep(1); n = st().cur; pad('swipe 3 -60 0'); check('ligar de novo: voltam a funcionar', until(lambda: st().cur != n, 3), st())
finally:
    sh(f'w31-saver --stop; killapps; rm -rf ~/bateria/* ~/figs; {f"echo {ms} > ~/bateria/.ms" if ms else ":"}; pkill -x w31-bar; sleep 2'); restore()
finish()
