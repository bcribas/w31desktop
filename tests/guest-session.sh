#!/bin/bash
# DENTRO da VM: instala o w31 e (re)inicia a sessao de verdade na tty1
export XDG_RUNTIME_DIR=/run/user/1000 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus
B=${W31_BUILD:-build} # W31_BUILD=build-rel: otimizada e sem ASan, para medir consumo (tests/power1.py)
cd ~/w31 && { [ -d $B ] || meson setup $B -Dbuildtype=debugoptimized -Dprefix=/usr >/dev/null; } && ninja -C $B >/dev/null && sudo meson install -C $B --no-rebuild >/dev/null || { echo "nao compilou"; exit 1; }
sudo rm -f /etc/polkit-1/rules.d/00-teste.rules # a suite net1 (ap.sh) autoriza tudo: com ela a lock1 nunca veria a janela de senha
sudo mkdir -p /etc/systemd/system/getty@tty1.service.d
printf '[Service]\nExecStart=\nExecStart=-/sbin/agetty --autologin dev --noclear %%I linux\nType=simple\n' | sudo tee /etc/systemd/system/getty@tty1.service.d/auto.conf >/dev/null
cat > ~/.bash_profile <<'E'
if [ "$(tty)" = /dev/tty1 ]; then
	export ASAN_OPTIONS=detect_leaks=0:abort_on_error=0:log_path=$HOME/asan UBSAN_OPTIONS=print_stacktrace=1:log_path=$HOME/ubsan
	[ -e ~/w31-sem-cursor ] && export WLR_NO_HARDWARE_CURSORS=1 # so para a suite lid1
	[ -e ~/w31-dois ] && export WLR_BACKENDS=drm,libinput,headless WLR_HEADLESS_OUTPUTS=1 # um segundo monitor, de mentira: a suite edge2
	export W31_PANEL=Virtual-1 # faz o papel da tela embutida de um laptop
	export W31_POWER_SUPPLY=$HOME/bateria # vazia: sem bateria. A suite bat1 poe uma ali
	export W31_FITS=$HOME/textos.log # os dialogos anotam ali o texto que nao couber
	[ -s ~/w31-lingua ] && export LANG=$(cat ~/w31-lingua) # a suite pt1 pede portugues
	exec w31-session > ~/w31.log 2>&1
fi
E
systemctl --user set-environment W31_POWER_SUPPLY=$HOME/bateria W31_FITS=$HOME/textos.log LANG=$(cat ~/w31-lingua 2>/dev/null || echo en_US.UTF-8) ASAN_OPTIONS=detect_leaks=0:abort_on_error=0:log_path=$HOME/asan UBSAN_OPTIONS=print_stacktrace=1:log_path=$HOME/ubsan
mkdir -p ~/bateria; rm -rf ~/bateria/*; rm -f ~/w31-medir ~/bateria/.ms; [ $B = build ] && echo 700 > ~/bateria/.ms
 rm -f ~/textos.log ~/asan* ~/ubsan* $XDG_RUNTIME_DIR/w31.{sock,state,env,fifo}
systemctl --user stop win31-session.target w31-session.target 2>/dev/null
sudo systemctl daemon-reload; sudo pkill -x river; sudo systemctl restart getty@tty1
for i in $(seq 100); do [ -S $XDG_RUNTIME_DIR/w31.sock ] && w31ctl list >/dev/null 2>&1 && break; sleep .2; done
. ~/w31/tests/env.sh; w31ctl list; wlr-randr | grep -E '^[A-Z]|current'; systemctl --user is-active w31-session.target graphical-session.target
grep -aiE 'error|erro|caiu' ~/w31.log | head; ls ~/asan* ~/ubsan* 2>/dev/null
