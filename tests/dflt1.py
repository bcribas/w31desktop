# Abrir um assunto do Painel e dar OK sem mexer em nada nao muda nada: o que a janela mostra de fabrica tem de ser o que ja vale
from lib import *
FILES = 'power saver sounds night colors wm displays pointer notify session'
def state():
    move(1500, 950); im = grab().crop((0, 24, W, H)) # sem a barra: o relogio anda
    return {'tempos': sh("pgrep -ax swayidle | cut -d' ' -f2-"), 'tampa e botao': sh("systemd-inhibit --list --no-pager --no-legend | grep -oE 'handle-[a-z-]+' | sort"), 'monitores': sh('wlr-randr'), 'imagem': hash(im.tobytes()),
            'idioma': sh("sed -n 's/^ *LANG *= *//p' ~/.config/w31/session.ini 2>/dev/null").strip() or 'en_US.UTF-8', 'relogio': sh('timedatectl show -p Timezone -p NTP'), 'volume': sh('wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>&1')}
backup(); sh(f'cd ~/.config/w31 && for f in {FILES}; do rm -f $f.ini; done; w31ctl desktop 1; killapps; w31ctl win-restore $(idof w31-progman); w31-idle >/dev/null 2>&1 & sleep 1.5'); a = state(); print(a['tempos'])
check('ponto de partida', 'timeout 1200 w31-idle --off' in a['tempos'], a)
for t in 'power desktop sounds sound color fonts mouse keyboard display datetime international programs notifications icons shortcuts'.split():
    ctl(t); key('ret'); shut = until(lambda: not st()['w31-control'], 3); shot('ok-' + t) if not shut else None
    check(t + ': OK fecha', shut, st()); time.sleep(.6); b = state(); check(t + ': OK sem mexer nao muda nada', a == b, {k: (a[k], b[k]) for k in a if a[k] != b[k]})
    sh('systemctl --user stop app-ctl; pgrep -x swayidle >/dev/null || { w31-idle >/dev/null 2>&1 & sleep .5; }'); a = state() # parar app-ctl leva junto o swayidle que a Energia abriu dentro dele; numa sessao de verdade nao ha app-ctl
print(sh(f'cd ~/.config/w31; for f in {FILES}; do [ -e $f.ini ] && echo "== $f" && cat $f.ini; done')); restore(); sh('w31-idle >/dev/null 2>&1 &'); finish()
