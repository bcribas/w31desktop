# Desktop estilo Windows 3.11 / NT 3.51 no Linux: proposta

[English](proposal.md) · **Português**

Data: 2026-12-22. **Aprovada e implementada**; como usar está no [README](../README.pt-BR.md). Este texto fica como registro
do porquê das escolhas.

Mudou desde a proposta: a área de status virou a barrinha móvel (ideia do usuário, como a do Office); o título duplo do
Emacs e os botões dos apps libadwaita foram resolvidos pelo tema da sessão, sem mexer na configuração de ninguém; o bloqueio
usa o swaylock; e o xdg-desktop-portal-wlr 0.9.0 precisou de uma correção (`packaging/xdpw-retry-timer.patch`).

## Recomendação

Não customizar GNOME nem XFCE, e não escrever um compositor do zero. Usar o **River** (compositor
Wayland já empacotado no Fedora 45) sem modificação, e escrever por cima dele:

| Peça | O que é |
|---|---|
| **Window manager** | Molduras, menu de controle, ícones de minimizados, Alt+Tab, desktops virtuais, overview |
| **Program Manager** | App normal com janelas de grupo internas (MDI), alimentado pelos `.desktop` instalados |
| **Serviços da sessão** | Notificações, área de status, seletor de tela para compartilhar, bloqueio de tela |
| **Sessão** | Entrada no GDM ao lado do GNOME, target systemd, configuração de portais, temas GTK/Qt |

No River, o compositor (vídeo, entrada, XWayland, captura) e o window manager são processos separados.
Nós escrevemos só a segunda parte, que é justamente onde mora a "cara" do Windows 3.1.

## Alternativas

| Caminho | Por que não é a primeira escolha |
|---|---|
| Extensão do GNOME | O Mutter não desenha moldura em janelas Wayland; seria preciso forçar por fora e refazer a cada versão |
| KDE/KWin + decoração própria | **Plano B.** Overview e portal prontos, mas traz o KDE junto e limita o comportamento. Não testado aqui |
| XFCE / progman / FROG | Dependem do X11. O compositor Wayland do XFCE (xfwl4) ainda está em fase inicial |
| labwc com tema | Moldura limitada ao formato de tema dele; ícones e overview exigiriam um fork |
| Compositor próprio | Controle total, mas anos de trabalho em coisas que não têm nada de Windows 3.1 |

## O que foi testado (VM Fedora 45, River 0.5.1, GPU via virgl)

| Requisito | Resultado |
|---|---|
| Moldura 3.1 em qualquer app | OK: Firefox, Chromium, Emacs, Telegram, Ptyxis, OBS, KWrite, xterm (X11) |
| Compartilhar tela no Firefox e no Chromium | OK, pelo portal |
| OBS captura de tela | OK, PipeWire, 30/30 FPS |
| Portal: capturar uma janela, visível ou em outro desktop | OK com cliente de teste (não testado pelos navegadores nem pelo OBS) |
| Minimizar para ícone no desktop | OK |
| Overview com 4 desktops ao vivo | OK, inclusive janelas de outros desktops |
| WM morto com `kill -9` | OK: apps continuam vivos e o novo WM reassume as janelas |

### Problemas encontrados

1. **Capturar só a janela do Firefox** traz uma faixa preta em cima e à esquerda. Acontece igual no labwc,
   então não é do River (é da wlroots ou do Firefox com ela). No overview dá para recortar; ao compartilhar
   só essa janela, precisa de correção na wlroots. Compartilhar a tela inteira não é afetado.
2. **Emacs (GTK3) mostra título duplo.** Resolve com `(add-to-list 'default-frame-alist '(undecorated . t))`
   (testado com o parâmetro equivalente no frame). Outros apps GTK3 comuns terão o mesmo problema.
3. **Apps libadwaita** mantêm a barra interna, que passa a parecer uma toolbar. Os botões próprios de
   fechar/minimizar apareceram no editor de texto e não no Ptyxis; falta garantir que sumam sempre.
4. **A sessão precisa exportar `XDG_SESSION_TYPE=wayland` e ativar `graphical-session.target`.** Sem isso
   os navegadores compartilham uma tela preta ou o portal nem inicia.

### Não testado

Hardware real, mais de um monitor, escala fracionária, notificações, bloqueio de tela, jogos.

## Riscos

- O River **proíbe contribuições feitas com IA**, inclusive relatos de bug, e a lista de WMs deles também não
  aceita. Podemos usá-lo normalmente, mas qualquer patch ou relato teria de ser escrito por você.
- O River é jovem nessa arquitetura (0.4 saiu em 2026), embora prometa protocolo estável.
- O conteúdo dos apps (Firefox, Telegram) continua moderno. Temas aproximam GTK e Qt, mas não 100%.

## Fases sugeridas

1. **WM usável no dia a dia:** mover, redimensionar, menu de controle, Alt+Tab, desktops, ícones, atalhos.
2. **Program Manager:** grupos, ícones, arrastar, propriedades, File > Run, detectar apps instalados.
3. **Modernidades:** overview, notificações, área de status, seletor de compartilhamento.
4. **Acabamento:** entrada no GDM, bloqueio, temas GTK/Qt, pacote RPM.

## Pastas

- `docs/`: este texto e imagens (as de `docs/img/1` a `6` são do protótipo).
- `vm/`: VM Fedora 45 (`run.sh` liga, `ssh.sh` entra, `inp.py` simula mouse e teclado).
- O protótipo descartável e as fontes de terceiros usadas para estudo ficaram fora do repositório; a lista está no
  [histórico](../HISTORY.pt-BR.md).
