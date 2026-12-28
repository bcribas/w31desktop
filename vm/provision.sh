# DENTRO da VM nova (chamado por vm/setup.sh): instala o que as suites usam
set -e -o pipefail
pacotes=(
	# compilar o w31 e gerar o pacote (com ASan e UBSan)
	gcc meson ninja-build rpm-build bsdtar libasan libubsan wayland-devel wayland-protocols-devel cairo-devel pango-devel librsvg2-devel
	libxkbcommon-devel systemd-devel json-glib-devel gdk-pixbuf2-devel libinput-devel
	# a sessao: o que o pacote pede e recomenda
	river xdg-desktop-portal xdg-desktop-portal-wlr xdg-desktop-portal-gtk xorg-x11-server-Xwayland pipewire pipewire-utils wireplumber
	pulseaudio-utils swaylock swayidle wlopm wlr-randr mate-polkit libnotify grim slurp wl-clipboard xdg-user-dirs xdg-utils gnupg2 pinentry-gnome3 gcr3
	NetworkManager-wifi nm-connection-editor cups cups-client cups-filters polkit upower brightnessctl playerctl gnome-disk-utility bluez
	gvfs gvfs-smb gvfs-fuse udisks2 bubblewrap gdm mesa-dri-drivers liberation-sans-fonts dejavu-sans-fonts terminus-fonts
	# os programas de todo dia, que as suites abrem de verdade
	firefox chromium emacs-pgtk ptyxis foot xterm nautilus gnome-text-editor kwrite pavucontrol obs-studio telegram-desktop mako
	gtk3-devel gtk4-devel-tools libadwaita-demo qt6-qtbase-examples # os mostruarios de cada biblioteca
	# video, imagem, D-Bus e aparelhos simulados
	pipewire-gstreamer gstreamer1-plugins-base gstreamer1-plugins-base-tools gstreamer1-plugins-good gstreamer1-plugin-openh264
	ImageMagick python3-gobject python3-dbus python3-dbusmock dbus-tools wayland-utils
	# net1 e fm3: Wi-Fi simulado, pastas de rede, conexao lenta
	kernel-modules-internal hostapd dnsmasq samba iproute-tc
)
cloud-init status --wait >/dev/null || true
sudo dnf -y install "https://mirrors.rpmfusion.org/free/fedora/rpmfusion-free-release-$(rpm -E %fedora).noarch.rpm" # so para o Telegram
sudo dnf -y upgrade
sudo dnf -y install "${pacotes[@]}"
# o portal do Fedora cai as vezes ao encerrar um compartilhamento; as suites cobram a versao corrigida
bash ~/xdpw/build-xdpw.sh; sudo dnf -y install --allowerasing ~/xdpw/out/xdg-desktop-portal-wlr-[0-9]*.rpm; rm -rf ~/xdpw
sudo systemctl set-default multi-user.target
sudo systemctl disable --now gdm smb nmb dnf5-automatic.timer dnf-makecache.timer 2>/dev/null || true
sudo dnf clean all
rpm -q river xdg-desktop-portal-wlr kernel-modules-internal
