#!/bin/bash
# DENTRO da VM do video: arruma o palco. palco.sh h|v [en]
. ~/w31/tests/env.sh
case $1 in h) modo=1920x1080@60 ;; v) modo=1080x1920@60 ;; esac
C=~/casa; V=~/w31/video; [ "$2" = en ] && en=1; t() { [ $en ] && echo "$1" || echo "$2"; } # a "pasta pessoal" de mentira que aparece no video
if [ ! -d $C ]; then
	if [ $en ]; then
		mkdir -p $C/{Documents/Contracts,Downloads,Pictures,Music,Projects/{w31/src,site},Videos}; touch $C/Documents/{Report.odt,Budget.ods,Cake-recipe.txt}; cp -r ~/w31/src/. $C/Projects/w31/src/
		for x in praia:beach serra:mountains por-do-sol:sunset noite:night cerrado:savanna neblina:fog inverno:winter ipe:ipe marte:mars lagoa:lagoon aurora:aurora cafezal:coffee-farm; do cp $V/bruto/Fotos/${x%:*}.jpg $C/Pictures/${x#*:}.jpg; done
	else
	mkdir -p $C/{Documentos/Contratos,Downloads,Fotos,Músicas,Projetos/{w31/src,site},Vídeos}; cp $V/bruto/Fotos/* $C/Fotos/
	touch $C/Documentos/{Relatório.odt,Orçamento.ods,Receita-de-bolo.txt}; cp -r ~/w31/src/. $C/Projetos/w31/src/
	fi
	mkdir -p ~/.config/foot; cp ~/w31/docs/foot.ini ~/.config/foot/foot.ini
	mkdir -p ~/.config/user-dirs; mkdir -p ~/ff; fxperfil ~/ff; echo 'user_pref("browser.tabs.inTitlebar",0); user_pref("intl.locale.requested","'$(t en-US pt-BR)'"); user_pref("extensions.autoDisableScopes",0); user_pref("browser.sessionstore.resume_from_crash",false); user_pref("browser.startup.couldRestoreSession.count",-1); user_pref("browser.sessionstore.max_resumed_crashes",0); user_pref("browser.translations.automaticallyPopup",false); user_pref("browser.ipProtection.enabled",false); user_pref("browser.toolbars.bookmarks.visibility","never");' >> ~/ff/user.js
	mkdir -p ~/.config/fastfetch; cat > ~/.config/fastfetch/config.jsonc <<J
{ "logo": { "type": "small" }, "modules": ["os", "kernel", { "type": "custom", "format": "$(t "w31, on top of river" "w31, sobre o river")", "key": "Desktop" }, { "type": "custom", "format": "$(t "9 programs in C" "9 programas em C")", "key": "$(t "Made of" "Feito de")" }, "colors"] }
J
	printf 'set -o vi\nPS1="C:\\\\\\\\W> "\n' > ~/.dosrc; echo ';;; -*- lexical-binding: t -*-
(setq inhibit-startup-screen t) (tool-bar-mode 0) (global-font-lock-mode 1)' > ~/.emacs
fi
A=~/.local/share/applications; mkdir -p $A; U=/usr/share/applications # os icones do Gerenciador de Programas abrem o que o video mostra
sed "s|^Exec=firefox.*|Exec=firefox --profile $HOME/ff --no-remote http://localhost/|" $U/org.mozilla.firefox.desktop > $A/org.mozilla.firefox.desktop
sed "s|^Exec=foot|Exec=foot -T MS-DOS bash --rcfile $HOME/.dosrc|" $U/foot.desktop > $A/foot.desktop
sed "s|^Exec=w31-mines.*|Exec=env W31_MINES_SEED=7 w31-mines|" $U/w31-mines.desktop > $A/w31-mines.desktop
mkdir -p ~/www; cp $V/pagina.html ~/www/index.html; [ $en ] && sed -i 's/Olá, 2026/Hello, 2026/; s/A web de hoje, sem saber que está em 1992/Today’s web, unaware that it’s 1992/' ~/www/index.html; pgrep -f 'http.server 80' >/dev/null || sudo systemd-run -q --collect --unit=pagina python3 -m http.server 80 --bind 127.0.0.1 --directory $HOME/www
printf '[saver]\nname = stars\n[stars]\ncount = 200\nspeed = 7\n[lines]\nshapes = 3\ncount = 16\nspeed = 5\n' > ~/saver.ini
killapps
mkdir -p ~/.config/w31; rm -f ~/.config/w31/{colors,bar,saver,mines,fileman,pointer}.ini ~/.config/w31/progman.ini
cat > ~/.config/w31/wm.ini <<'I'
zoom = 1
smooth-fonts = 1
animation = normal
terminal = foot
overview-fps = 30
[input]
cursor-size = 32
I
wlr-randr --output Virtual-1 --custom-mode $modo --scale 2; sleep .5
# os grupos do Gerenciador de Programas: poucos
g() { printf '[group]\nname = %s\nrect = %s\nstate = %s\n' "$1" "$2" "$3"; shift 3; printf 'item = %s\n' "$@"; echo; }
{ printf '[settings]\nminimize-on-use = 0\nicons-16 = 0\n\n'
  g $(t Development Desenvolvimento) '0 0 428 233' 1 org.gtk.Demo4 org.gtk.WidgetFactory4
  g $(t Accessories Acessórios) '0 0 428 233' 1 org.gnome.TextEditor org.kde.kwrite org.gnome.DiskUtility
  g Internet '90 130 350 150' 1 org.mozilla.firefox chromium-browser org.telegram.desktop
  g $(t Multimedia Multimídia) '0 0 428 233' 1 com.obsproject.Studio org.pulseaudio.pavucontrol
  g $(t Games Jogos) '110 150 260 130' 1 w31-mines
  g $(t StartUp Iniciar) '0 0 428 233' 1
  g $(t Main Principal) "$([ $1 = h ] && echo '20 16 428 190' || echo '20 16 428 190')" 0 w31-control w31-fileman org.mozilla.firefox emacs foot org.telegram.desktop com.obsproject.Studio org.gnome.Ptyxis
  echo '[known]'; ls /usr/share/applications ~/.local/share/applications 2>/dev/null | sed -n 's/\.desktop$//p' | sort -u | sed 's/^/id = /'; } > ~/progman.novo
pkill -KILL -x w31-progman; cp ~/progman.novo ~/.config/w31/progman.ini; w31ctl reload; sleep 2; cp ~/saver.ini ~/.config/w31/; w31ctl desktop 1; w31ctl list
