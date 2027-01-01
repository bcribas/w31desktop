# DENTRO da VM 3 (chamado por tests/upgrade.sh): ~/novo.rpm e, se houver, ~/antigo.rpm
export XDG_RUNTIME_DIR=/run/user/1000 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus
check() { if eval "$2"; then echo "ok     $1"; else echo "FALHOU $1"; w31ctl list 2>&1 | sed 's/^/       /'; fi; }
wins() { w31ctl list | grep '^win' | cut -d' ' -f2-3,5- | sort; } # sem as marcas (foco), que podem mudar
login() { # entra pela tty1, como depois de sair da sessao
	sudo systemctl restart getty@tty1
	for i in $(seq 100); do sleep .3; w31ctl list 2>/dev/null | grep -q w31-progman && pgrep -x w31-bar >/dev/null && break; done; sleep 2
	export WAYLAND_DISPLAY=$(ls $XDG_RUNTIME_DIR | grep -m1 '^wayland-[0-9]$')
}
inst() { sudo dnf -y install --no-gpgchecks "$@" > dnf.log 2>&1; r=$?; grep -iE '^error|rpmsave|rpmnew' dnf.log; return $r; }
tudo() { for p in river w31-wm w31-bar w31-progman swayidle; do [ "$(pgrep -xc $p)" = 1 ] || { echo "       $p: $(pgrep -xc $p)"; return 1; }; done; }

chaves() { # o agente de chaves SSH, no primeiro login depois de ligar
	systemctl --user cat gcr-ssh-agent.socket >/dev/null 2>&1 || return 0
	tr '\0' '\n' < /proc/$(pgrep -x w31-progman)/environ | grep -q '^SSH_AUTH_SOCK=.'
}

cloud-init status --wait >/dev/null; first=novo.rpm; [ -f antigo.rpm ] && first=antigo.rpm
inst ./$first foot; check "instala ($(rpm -q w31))" "[ $r = 0 ]"
systemctl --user daemon-reload; systemctl --user start pipewire.socket pipewire-pulse.socket wireplumber # acabaram de ser instalados: num computador ja estariam no ar
sudo mkdir -p /etc/systemd/system/getty@tty1.service.d
printf '[Service]\nExecStart=\nExecStart=-/sbin/agetty --autologin dev --noclear %%I linux\nType=simple\n' | sudo tee /etc/systemd/system/getty@tty1.service.d/auto.conf >/dev/null
printf '[ "$(tty)" = /dev/tty1 ] && exec w31-session > ~/w31.log 2>&1\n' > ~/.bash_profile; sudo systemctl daemon-reload
login; check "a sessao abre inteira" tudo
[ $first = novo.rpm ] && check "os programas sabem do agente de chaves SSH" chaves

if [ -f antigo.rpm ]; then
	systemd-run --user -q foot -T um; sleep 1; w31ctl desktop 2 >/dev/null; systemd-run --user -q foot -T dois; sleep 1; w31ctl desktop 1 >/dev/null; sleep .5
	printf '# minhas coisas\ndesktop = 004080\n\n[keys]\nSuper+e = exec foot\n' > ~/.config/w31/wm.ini; w31ctl reload >/dev/null; sleep .5; cp ~/.config/w31/wm.ini ini.antes; antes=$(wins)
	check "duas janelas, em dois desktops" '[ $(echo "$antes" | grep -c foot) = 2 ]'
	inst ./novo.rpm; check "atualiza com a sessao aberta ($(rpm -q w31))" "[ $r = 0 ]"
	w31ctl restart >/dev/null; sleep 2.5; check "o window manager novo assume, com cada janela no lugar" '[ "$(wins)" = "$antes" ]'
	wpctl set-volume @DEFAULT_AUDIO_SINK@ 40%; w31ctl volume up >/dev/null; sleep .8; check "as teclas de volume funcionam antes de sair da sessao" 'wpctl get-volume @DEFAULT_AUDIO_SINK@ | grep -q 0.45'
	w31ctl quit now >/dev/null 2>&1; sleep 1; systemctl --user stop gvfs-daemon gcr-ssh-agent.socket 2>/dev/null; systemctl --user unset-environment SSH_AUTH_SOCK
	login; check "sai e entra de novo" tudo; check "os programas sabem do agente de chaves SSH, mesmo que ninguem o tenha chamado" chaves
	check "a configuracao da pessoa ficou como estava" 'cmp ini.antes ~/.config/w31/wm.ini'
fi
check "o pacote esta inteiro no disco" 'rpm -V w31'
inst man-db glibc-langpack-pt; le() { LC_ALL=$1 MANWIDTH=80 man $2 2>&1 | head -12; } # as paginas, como cada pessoa as ve
check "man w31 em ingles" 'le en_US.UTF-8 w31 | grep -q "^NAME" && le en_US.UTF-8 w31-wm.ini | grep -q "^SYNOPSIS"'
check "man w31 em portugues" 'le pt_BR.UTF-8 w31 | grep -q "^DESCRIÇÃO" && le pt_PT.UTF-8 w31-wm.ini | grep -q "^SINOPSE"'
check "nada caiu" '! coredumpctl list --no-pager 2>/dev/null | grep -E "w31|river"'
echo fim
