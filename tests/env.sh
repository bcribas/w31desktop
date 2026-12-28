# DENTRO da VM: funcoes para testar pela linha de comando
export XDG_RUNTIME_DIR=/run/user/1000 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus
eval "$(systemctl --user show-environment | grep -E '^(WAYLAND_DISPLAY|DISPLAY|XDG_CURRENT_DESKTOP|XDG_SESSION_TYPE)=' | sed 's/^/export /')"
app() { local u=$1; shift; systemctl --user stop app-$u 2>/dev/null; systemctl --user reset-failed app-$u 2>/dev/null; systemd-run --user -q --collect -p ExitType=cgroup --unit=app-$u "$@"; } # ExitType: o Firefox as vezes se reinicia sozinho
killapps() { # fecha tudo menos o Program Manager
	for u in $(systemctl --user list-units "app-*.service" --all --no-legend --plain | cut -d" " -f1); do systemctl --user stop $u & done; wait
	for i in 1 2 3 4 5 6 7 8; do [ $(nwin) = 0 ] && break; w31ctl list | grep ^win | grep -v w31-progman | cut -d' ' -f2 | while read i; do w31ctl win-close $i >/dev/null; done; sleep .25; done
	[ $(nwin) = 0 ] || { pkill -x emacs; pkill firefox; pkill -x Telegram; pkill chromium; pkill -f xdg-desktop-portal-gtk; sleep .5; }
}
nwin() { w31ctl list | grep ^win | grep -vc w31-progman; }
waitwin() { for i in $(seq 100); do [ $(nwin) -ge $1 ] && return; sleep .1; done; echo "so $(nwin) de $1 janelas"; }
idof() { w31ctl list | grep "$1" | head -1 | cut -d' ' -f2; }
idt() { w31ctl list | grep -m1 -P "^win .* $1\t" | cut -d' ' -f2; } # pelo nome exato do programa (idof casaria tambem com pedacos do identificador)
fxperfil() { # um perfil novo do Firefox, sem as telas de boas-vindas
	rm -rf "$1"; mkdir -p "$1"; cat > "$1/user.js" <<'E'
user_pref("browser.aboutwelcome.enabled",false);
user_pref("browser.startup.homepage_override.mstone","ignore");
user_pref("datareporting.policy.dataSubmissionEnabled",false);
user_pref("browser.tabs.inTitlebar",1);
user_pref("termsofuse.bypassNotification",true);
user_pref("trailhead.firstrun.didSeeAboutWelcome",true);
user_pref("sidebar.revamp",false);
user_pref("toolkit.startup.max_resumed_crashes",-1);
E
}
