Name:           w31
Version:        0.1.0
Release:        14%{?dist}
Summary:        Classic early-90s desktop with modern plumbing, on top of the river compositor
License:        GPL-3.0-or-later
Source0:        %{name}-%{version}.tar.gz
BuildRequires:  gcc meson pkgconfig(wayland-client) pkgconfig(wayland-protocols) pkgconfig(cairo) pkgconfig(pangocairo)
BuildRequires:  pkgconfig(libinput) pkgconfig(libudev)
BuildRequires:  pkgconfig(librsvg-2.0) pkgconfig(xkbcommon) pkgconfig(libsystemd) systemd-rpm-macros
BuildRequires:  python3 bsdtar
BuildRequires:  pkgconfig(gio-2.0) pkgconfig(gio-unix-2.0) pkgconfig(json-glib-1.0) pkgconfig(gdk-pixbuf-2.0)
Requires:       river >= 0.5 xdg-desktop-portal-wlr xdg-desktop-portal-gtk
Requires:       liberation-sans-fonts xorg-x11-server-Xwayland glib2 shared-mime-info
Recommends:     pipewire-utils swaylock swayidle wlopm mate-polkit wireplumber pulseaudio-utils libnotify ptyxis grim slurp wl-clipboard xdg-user-dirs xdg-utils
# A janela que pede a senha do gpg, das chaves ssh e do chaveiro (no GNOME ela e' do gnome-shell)
Recommends:     gnupg2 pinentry-gnome3 gcr3
# Painel de Controle
Recommends:     wlr-randr NetworkManager nm-connection-editor cups cups-client polkit upower brightnessctl playerctl gnome-disk-utility
# Gerenciador de Arquivos
Recommends:     gvfs gvfs-smb gvfs-fuse udisks2 bsdtar bubblewrap

%description
A window manager, a Program Manager, a File Manager, a Control Panel, a floating button
bar with tray, battery, notifications and clock, screen savers, a minefield, and a screen-share chooser that look and feel like
a 1992 desktop, with virtual desktops, a live overview, thumbnails, network drives, and
screen sharing in browsers and OBS.

%prep
%autosetup

%build
%meson
%meson_build

%install
%meson_install

# tests/unit: tudo o que nao precisa de tela. As suites de tela (tests/run.sh) rodam numa VM
%check
%meson_test

# o acesso ao touchpad (gestos) vale ja, sem reiniciar o computador
%post
udevadm control --reload >/dev/null 2>&1 || :
udevadm trigger --subsystem-match=input --property-match=ID_INPUT_TOUCHPAD=1 --action=change >/dev/null 2>&1 || :

%postun
udevadm control --reload >/dev/null 2>&1 || :

%files
%license LICENSE
%doc README.md README.pt-BR.md
%{_bindir}/w31*
%{_mandir}/man1/w31*
%{_mandir}/man5/w31*
%{_mandir}/man7/w31*
%lang(pt) %{_mandir}/pt/man1/w31*
%lang(pt) %{_mandir}/pt/man5/w31*
%lang(pt) %{_mandir}/pt/man7/w31*
%{_datadir}/w31/
%{_datadir}/applications/w31-*.desktop
%{_datadir}/applications/w31-mimeapps.list
%{_datadir}/icons/hicolor/scalable/apps/w31-*.svg
%{_datadir}/wayland-sessions/w31.desktop
%{_datadir}/xdg-desktop-portal/w31-portals.conf
%{_userunitdir}/w31-session.target
%{_userunitdir}/w31-gpg.socket
%{_userunitdir}/w31-gpg.service
%{_udevrulesdir}/70-w31-touchpad.rules
%config(noreplace) %{_sysconfdir}/xdg/xdg-desktop-portal-wlr/w31

%changelog
* Sat Jan 02 2027 w31 <w31@localhost> - 0.1.0-14
- A sessao caia quando o monitor se desconectava mais de uma vez com a tela apagada e chegava um aviso (desde a 0.1.0-12)
- Barra: um aviso que estava na tela quando o monitor sumiu volta com ele, em vez de derrubar a barra no aviso seguinte

* Fri Jan 01 2027 w31 <w31@localhost> - 0.1.0-13
- Manuais: uma pagina para cada programa, duas para os arquivos de configuracao e uma de visao geral (man w31), em ingles e portugues

* Fri Jan 01 2027 w31 <w31@localhost> - 0.1.0-12
- A tela apagada por inatividade continua apagada nos monitores que se desconectam ao dormir e voltam em seguida

* Wed Dec 30 2026 w31 <w31@localhost> - 0.1.0-11
- Atalhos da barra: num terminal, cada clique abre mais uma janela; Ctrl+clique e o botao do meio abrem outra tambem no Ptyxis

* Tue Dec 29 2026 w31 <w31@localhost> - 0.1.0-10
- O mouse sem fio que dorme e volta continua valendo para as molduras, os icones, a barra e os programas do w31
- O monitor que se desconecta ao dormir volta com a resolucao e a frequencia escolhidas
- Arrastar uma janela ate a borda da tela: ela para ali, passa se insistir, e com o ponteiro na borda uma moldura mostra onde encaixa
- Alt+Tab e Alt+Esc so entre as janelas abertas, com uma borda em volta da que vai receber o foco

* Mon Dec 28 2026 w31 <w31@localhost> - 0.1.0-9
- Monitores: a frequencia escolhida passa a valer; antes ficava sempre a primeira daquela resolucao

* Mon Dec 28 2026 w31 <w31@localhost> - 0.1.0-8
- O agente de chaves SSH vale ja no primeiro login depois de ligar o computador
- README tambem em ingles

* Sun Dec 27 2026 w31 <w31@localhost> - 0.1.0-7
- Executar e o Gerenciador de Programas acham o que esta em ~/.local/share/applications, com subpastas; a sessao passa pelo shell de login, entao ~/.local/bin e o ~/.bash_profile valem; busca tambem por palavras-chave e descricao
- Foto da tela com som e clarao, e aviso quando nao da certo
- A lista de avisos se limpa sozinha: resolvido, retirado pelo programa, visto na janela dele, ou com mais de uma hora (da para mudar)
- Teclas de volume e de brilho mostram a porcentagem; o volume toca um som curto; o brilho nunca chega a zero
- Quem pede para a tela nao apagar (videos, apresentacoes, portal, systemd-inhibit) e' atendido
- Desktop novo entre dois que ja existem: Super+N, Super+Shift+N, nos menus, ou soltando a janela entre dois na tela de desktops
- Programas de terminal abrem no terminal escolhido em Programas Padrao

* Thu Dec 24 2026 w31 <w31@localhost> - 0.1.0-6
- Minimizar e restaurar com animacao: a janela encolhe ate virar o icone e volta a partir dele
- O icone de uma janela minimizada nao cai mais sobre o do Gerenciador de Programas, nem sobre quem ocupou a vaga dela
- Barra de titulo e botoes dos programas GNOME (Ptyxis e outros) respondem em toda a altura; compose e acentos funcionam neles
- Senhas do gpg e do ssh lembradas ate o fim da sessao; a janela que as pede vem junto (gcr3)
- Programas padrao escolhidos no Painel de Controle valem tambem para o xdg-open
- Gasto de energia medido e reduzido: parado, o ambiente nao acorda o processador; protetores de tela na metade do ritmo na bateria
- A janela de senha abre no centro mesmo com o computador ocupado

* Thu Dec 24 2026 w31 <w31@localhost> - 0.1.0-5
- Tamanho da interface de 100% a 400%, na hora, escolhido pelo monitor na primeira vez; letras suavizadas; nitido em monitor com escala
- Gestos de tres dedos no touchpad; animacoes ao trocar de desktop, abrir a tela de desktops, maximizar e encostar
- Atalhos para metades e quartos; o arranjo mostra tudo o que nao esta minimizado
- Menus e listas fecham ao clicar fora ou de novo; duplo clique na caixa de controle mais tolerante
- Mudar uma configuracao nao reinicia o window manager; reiniciado, cada janela volta ao seu desktop
- "Sobre" dos programas GNOME legivel tambem no modo escuro e no alto contraste; a barra muda de tamanho inteira

* Thu Dec 24 2026 w31 <w31@localhost> - 0.1.0-4
- Bateria na barra; o botao de ligar pergunta o que fazer; protetores de tela; sons; Campo Minado
- Icones e sons do Windows 3.1 a partir da copia do proprio usuario
- Testes que rodam ao gerar o pacote; uma sessao que caiu nao atrapalha mais a seguinte; a tela apaga no tempo que a Energia mostra

* Wed Dec 23 2026 w31 <w31@localhost> - 0.1.0-3
- Energia: o que fazer ao fechar a tampa; com monitor externo, so a tela embutida apaga

* Wed Dec 23 2026 w31 <w31@localhost> - 0.1.0-2
- Grupo Principal: Painel de Controle e Gerenciador de Arquivos; atalhos para arranjar as janelas

* Wed Dec 23 2026 w31 <w31@localhost> - 0.1.0-1
- Primeira versao
