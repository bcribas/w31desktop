# w31

[English](README.md) · **Português**

Um desktop para Linux com a cara e os modos do Windows 3.11 / NT 3.51 — e o encanamento de hoje.

> **Este é um projeto feito em vibe coding.** O autor diz o que quer, decide e usa; o código, os testes e a documentação são escritos
> por uma IA, o Claude (Claude Code). O que segura a qualidade são os testes automáticos: toda mudança traz o seu, e todos rodam a cada
> versão. Como foi, etapa por etapa, está no [histórico](HISTORY.pt-BR.md).

![O Gerenciador de Programas, o Gerenciador de Arquivos, o Painel de Controle e a barrinha](docs/img/w31-pt.png)

[Vídeo de um minuto](https://github.com/bcribas/w31desktop/releases/download/v0.1.0-9/w31-x.mp4)

São nove programas pequenos em C sobre o compositor [river](https://codeberg.org/river/river) (sem modificá-lo):

| Programa | O que faz |
|---|---|
| `w31-wm` | Janelas: moldura, menu de controle, ícones minimizados no fundo, Lista de Tarefas, Alt+Tab, desktops, visão geral |
| `w31-progman` | O Gerenciador de Programas: grupos, itens, arrastar, Propriedades, Executar, grupo Iniciar |
| `w31-fileman` | O Gerenciador de Arquivos: árvore e pasta lado a lado, unidades, miniaturas, rede, lixeira, busca, compactados |
| `w31-control` | O Painel de Controle: cores, ponteiro, atalhos, impressoras, rede e o resto |
| `w31-bar` | A barrinha móvel: atalhos, desktop atual, avisos, bandeja, volume, rede, bateria, relógio; e a janela "O que você quer fazer?" do botão de ligar |
| `w31-share` | A janela "o que compartilhar?" quando o navegador ou o OBS pede a tela |
| `w31-saver` | Os protetores de tela |
| `w31-mines` | O Campo Minado |
| `w31ctl` | Comanda o window manager pela linha de comando |

A interface aparece em português ou em inglês, conforme o idioma da sessão.

Mais: [como rodar os testes](docs/testing.pt-BR.md) · [histórico do projeto](HISTORY.pt-BR.md) ·
[a proposta original, com as alternativas comparadas](docs/proposal.pt-BR.md)

## Instalar (Fedora 45)

Baixe o `.rpm` da [última versão](https://github.com/bcribas/w31desktop/releases/latest) e instale:

```sh
sudo dnf install --no-gpgchecks ./w31-0*.rpm
```

Ou gere você mesmo:

```sh
sudo dnf install rpm-build gcc meson 'pkgconfig(wayland-client)' 'pkgconfig(wayland-protocols)' 'pkgconfig(cairo)' \
  'pkgconfig(pangocairo)' 'pkgconfig(librsvg-2.0)' 'pkgconfig(xkbcommon)' 'pkgconfig(libsystemd)' \
  'pkgconfig(gio-unix-2.0)' 'pkgconfig(json-glib-1.0)' 'pkgconfig(gdk-pixbuf-2.0)' \
  'pkgconfig(libinput)' 'pkgconfig(libudev)' python3 bsdtar
packaging/build-rpm.sh
sudo dnf install --no-gpgchecks packaging/out/w31-0*.rpm
```

Quem já tem as VMs de teste pode gerar o pacote nelas, sem instalar nada disso no computador: `packaging/build-in-vm.sh`.

Saia da sessão e escolha **W31** na engrenagem da tela de login. O GNOME continua lá, intacto: a sessão
lê o teclado, o mouse e o cursor que você ajustou nele, mas não muda nada da configuração dele.

**xdg-desktop-portal-wlr 0.9.0** tem um defeito que o derruba, às vezes, ao encerrar um compartilhamento.
`packaging/build-xdpw.sh` recompila o pacote do Fedora com a correção (`packaging/xdpw-retry-timer.patch`).

## Teclas

| | |
|---|---|
| Super (sozinha) | Visão geral de todos os desktops |
| Super+1…9, 0, -, = | Vai para o desktop 1 a 12 (com Shift, leva a janela junto) |
| Super+PgUp/PgDn, Ctrl+Alt+←/→ | Desktop anterior/seguinte (com Shift, leva a janela junto) |
| Super+` | Volta ao último desktop |
| Super+N, Super+Shift+N | Abre um desktop novo logo depois deste; leva a janela para um novo, sozinha. Os seguintes andam uma casa |
| Super+←/→, Super+↑/↓ | Encosta a janela na metade da tela; maximiza/restaura. Em seguida, a partir da metade: ↑/↓ passa para o quarto de cima/de baixo |
| Super+Ctrl+↑/↓ | Metade de cima, metade de baixo |
| Super+Ctrl+U, I, J, K | Quartos: em cima à esquerda, em cima à direita, embaixo à esquerda, embaixo à direita |
| Super+Ctrl+=, -, 0 | Aumenta, diminui e volta ao original o tamanho de toda a interface |
| Super+T, Super+C | Mostra lado a lado tudo o que não está minimizado (Gerenciador de Programas também); em cascata |
| Super+V, Super+H | Em colunas, em linhas |
| Super+M | A janela ativa grande à esquerda, as outras empilhadas à direita |
| Super+Z | Desfaz o último arranjo |
| Super+Shift+setas | Leva a janela para o outro monitor |
| Super+arrastar | Move a janela (botão direito: redimensiona) |
| Arrastar até a borda da tela | A janela para na borda, e passa se você insistir. Com o ponteiro na própria borda, uma moldura mostra onde ela encaixa ao soltar: metade esquerda, direita, de cima ou de baixo, ou um quarto, perto dos cantos |
| Alt+Tab, Super+Tab | Troca de janela (deste desktop / de todos). Uma borda mostra qual vai receber o foco; as minimizadas ficam de fora |
| Ctrl+Esc | Lista de Tarefas |
| Super+P / Super+Espaço | Gerenciador de Programas / Executar |
| Super+E, Super+I | Gerenciador de Arquivos, Painel de Controle |
| Super+Enter | Terminal |
| Alt+Espaço | Menu de controle da janela |
| Alt+F4 | Fecha |
| Super+L | Bloqueia a tela |
| Super+D, Super+Shift+D | Mostra o fundo; restaura todas as minimizadas |
| Super+F11 | Tela cheia |
| Super+Shift+Espaço | Próximo layout de teclado |
| Print, Shift+Print | Foto da tela (ou de um pedaço) em Imagens e na área de transferência, com um som e um clarão |
| Clique num atalho da barra | Abre o programa, ou vai até a janela dele se já estiver aberto. Ctrl+clique ou o botão do meio abrem mais uma; os terminais abrem mais uma a cada clique |
| Teclas de volume e de brilho | Mudam de 5 em 5% e mostram uma barra com a porcentagem; o volume também toca um som curto |
| Super+Shift+R | Relê a configuração sem fechar nada |

Para mudar: Painel de Controle › Atalhos. Dá para trocar, desligar e criar atalhos para qualquer programa.

## Desktops

São criados conforme o uso: há sempre um vazio no fim, e os que ficam vazios somem. Para pôr algo **no meio** sem rearranjar o
resto: Super+N abre um vazio logo depois do atual (o que se abrir ali fica ali), e Super+Shift+N leva a janela ativa para um
só dela. Também dá pelo menu da janela (Mandar para o Desktop › Novo), pelo botão direito no número do desktop na barra, e, na
tela com todos os desktops, soltando a janela no vão entre dois. Para uma posição qualquer: `w31ctl desktop insert 2`.

## Touchpad

Com três dedos (ou quatro): para a direita vai ao desktop da esquerda, para a esquerda ao da direita, acompanhando os
dedos; para cima abre a tela com todos os desktops; para baixo volta. Desliga-se em Painel de Controle › Mouse › Touchpad.

O River só conta esses gestos à janela que está debaixo do ponteiro; por isso o window manager lê o touchpad por conta
própria. A regra `70-w31-touchpad.rules` dá esse acesso a quem está sentado ao computador, só ao touchpad: teclados e
mouses continuam fechados.

## Tamanho e animações

Painel de Controle › Fontes tem o tamanho da interface (de 100% a 400%, até onde as janelas cabem no monitor) e a suavização
das letras; o menu Opções do Gerenciador de Programas também aumenta e diminui. Vale na hora, sem fechar nada. Na primeira
vez o tamanho é escolhido pela densidade da tela.

As animações (nenhuma, rápidas, normais, lentas) estão em Área de Trabalho: a troca de desktop, a tela de desktops, maximizar e
encostar, e a janela que encolhe até virar o ícone ao minimizar e volta crescendo a partir dele. O foco muda no primeiro
instante; a animação não atrasa o teclado.

O tamanho da barra é à parte: botão direito nela › Mudar o Tamanho da Barra.

## Painel de Controle

No grupo Principal, ou Super+I. Cores (esquemas prontos e paleta), Fontes, Área de Trabalho (padrão e papel de
parede), Mouse (velocidade, touchpad, cores e tamanho do ponteiro), Teclado, Atalhos, Impressoras, Rede (Wi‑Fi,
endereços, VPN, ponto de acesso), Bluetooth, Som (o que toca em cada evento), Volume, Ícones, Monitores (arrastar, resolução, escala, luz noturna), Energia, Data e
Hora, Internacional, Programas Padrão, Notificações e Sistema. Cada item também abre direto: `w31-control network`.

Aparência, teclas, monitores, idioma e programas padrão valem **só nesta sessão**. Rede, impressoras, Bluetooth, som,
fuso e nome do computador são do sistema, e portanto aparecem também no GNOME.

**Tampa do laptop** (Energia): suspender, bloquear ou só apagar a tela, na tomada e na bateria. O padrão é suspender e voltar
pedindo a senha. Com outro monitor em uso, fechar a tampa só apaga a tela embutida e as janelas vão para o outro. Quem
suspende é o systemd; a sessão só assume a tampa quando a escolha é outra, e se ela falhar volta a valer a suspensão. Se a
tela embutida não se chamar `eDP-…`, diga o nome em `~/.config/w31/env`: `W31_PANEL=…`.

**Botão de ligar** (Energia): por padrão, pergunta: suspender, reiniciar, desligar, bloquear ou encerrar a sessão. Antes de
desligar ou reiniciar, espera os programas fecharem, porque algum pode ter o que salvar. Com a tela apagada, o botão só a
acende; com a tela trancada, suspende. Se a barra não estiver no ar, vale o comportamento do sistema.

**Bateria**: aparece na barra se o computador tiver uma, com avisos em 20, 10 e 5%.

**Protetor de tela** (Área de Trabalho): campo de estrelas, letreiro, linhas coloridas ou tela preta; com senha, a tela já
fica trancada por baixo do desenho. De fábrica, estrelas depois de 5 minutos, sem senha.

**Tela apagada por inatividade** (Energia): fica apagada até alguém tocar no teclado ou no mouse, também nos monitores que se
desconectam ao dormir e voltam em seguida. Enquanto isso, para os programas, não há monitor nenhum: os abertos continuam, mas o foot
não abre uma janela nova.

**Vídeos e apresentações**: quem pede para a tela não apagar é atendido (Firefox, Chrome, VLC, mpv, programas em Flatpak,
`systemd-inhibit --what=idle`): nem protetor, nem bloqueio, nem suspensão por tempo, até o vídeo parar. Com a tela trancada à mão,
ela apaga do mesmo jeito.

**Notificações**: a lista do envelope se limpa sozinha. Um aviso sai dela quando é clicado ou fechado, quando o próprio programa o
retira, quando você vai até a janela do programa, ou depois de uma hora (de 10 minutos a "até eu limpar"); o tempo longe do
computador não conta.

**Programas Padrão**: a escolha vale para o Gerenciador de Arquivos, para o `xdg-open` e para o que abre arquivos por eles.
Trocar o programa de Texto troca também o de código-fonte que estava com o anterior. Fica em `~/.config/w31-mimeapps.list`;
o GNOME continua com as escolhas dele.

**Senhas do gpg e do ssh**: digitadas uma vez, valem até o fim da sessão. Quem define prazos em `~/.gnupg/gpg-agent.conf`
(`default-cache-ttl`, `max-cache-ttl`) fica com os seus. Para esquecer antes: `gpgconf --reload gpg-agent`.

**Acentos e compose** nos programas GTK 4 dependem de `GTK_IM_MODULE=gtk-im-context-simple`, que a sessão define. Quem usa
fcitx ou ibus põe o seu em `~/.config/w31/env`.

## Terminal: o foot com cara de MS-DOS

O terminal de fábrica é o Ptyxis. Para algo mais no clima, `docs/foot.ini` é uma configuração pronta do foot: 80×25, letras de
bitmap (Terminus), as 16 cores do VGA, cursor de traço, e um tema claro como o do Bloco de Notas em Ctrl+Shift+F10. É só uma
recomendação; não vem no pacote.

```sh
sudo dnf install foot terminus-fonts
mkdir -p ~/.config/foot && cp docs/foot.ini ~/.config/foot/
```

Depois, Painel de Controle › Programas Padrão › Terminal › Foot: passa a valer no Super+Enter, no Gerenciador de Arquivos e para
os programas que rodam em terminal.

É também o que recomendamos para programas como o Claude Code. Comparados com a versão 2.1.358 dele:

| | foot, com esta configuração | Ptyxis |
|---|---|---|
| Colar uma imagem | **Ctrl+V** (Ctrl+Shift+V cola só texto) | Ctrl+V ou Ctrl+Shift+V |
| Shift+Enter pula linha | Sim | Não: envia a mensagem |
| Por ssh | `TERM=xterm-256color`: nada a instalar do outro lado | Igual |

Quem busca a imagem é o próprio programa, com o `wl-paste` (pacote `wl-clipboard`), então isso vale para programas que rodam no seu
computador, não para os que estão do outro lado de um ssh. Se você já tem um `foot.ini`, basta acrescentar `term=xterm-256color` em
`[main]`.

Aberto de dentro de outro terminal (`foot top`), o foot 1.28 escreve `compositor does not implement the xdg-toplevel-icon protocol`. É só um
aviso, e nada deixa de funcionar: o river não tem esse protocolo, que dá um ícone próprio a cada janela. O `foot.ini` não tem opção para
calá-lo; uma linha no `~/.bashrc` tem, e os erros de verdade continuam aparecendo:

```sh
alias foot='foot --log-level=error'
```

## Consumo de energia

Parado, o ambiente não acorda o processador: não há relógio interno, animação nem leitura periódica, só a virada do minuto na
barra e uma conferida na bateria a cada dois minutos (as mudanças chegam por aviso do UPower). O que está minimizado, noutro
desktop, atrás de uma janela maximizada ou com a tela apagada não é desenhado.

Medido numa máquina virtual, em milissegundos de processador por segundo (10 = 1% de um núcleo) e vezes por segundo que acorda:

| Situação | w31 (tudo que é nosso) | river | quadros/s |
|---|---|---|---|
| Parado, com ou sem programas abertos | 0,03 · 0,3 | 0,03 · 0,8 | 0 |
| Digitando num terminal | 0,1 · 0,4 | 8 · 124 | 5 |
| Dedo andando no touchpad | 4,7 · 49 (0 com os gestos desligados) | 4 · 48 | 0 |
| Arrastando uma janela | 2 · 34 | 300 · 605 | 26 |
| Terminal rolando sem parar, à vista | 0 | 260 · 810 | 36 |
| O mesmo, minimizado, coberto ou noutro desktop | 0 | 0 a 3 | 0 |
| Tela de desktops aberta, tudo parado | 0 | 0 | 0 |
| Um aviso na tela, painéis abertos | 0 a 2 | 0 a 7 | 0 a 1 |
| Protetor de tela, na tomada / na bateria | 24 a 36 | 140 a 540 | 30 a 60 / 15 a 30 |
| Protetor "tela preta", tela apagada | 0 | 0 | 0 |

O river, ali, desenha sem placa de vídeo; num computador de verdade gasta bem menos que isso. Na mesma máquina, parado, o
`gnome-shell` acorda de 5 a 7 vezes por segundo e gasta de 0,7 a 2,6 ms.

O que gasta de verdade é a tela acesa. Na bateria: tela preta em vez de desenho no protetor, apagar a tela mais cedo e
escolher um tempo em **Suspender na bateria** (Energia; de fábrica, nunca).

O agente de senha do MATE e o portal GTK (seletor de arquivos dos navegadores), depois do primeiro uso, acordam duas vezes por
segundo (0,05 ms): vem da biblioteca de imagens do Fedora (glycin), não daqui.

`tests/consumo.py` refaz a tabela; `tests/power1.py` falha se alguma parte voltar a gastar à toa.

## Os ícones e sons originais

O pacote não traz nada da Microsoft. Quem tem uma cópia do Windows 3.1, 3.11 ou NT 3.51 pode usar os dela: Painel de Controle ›
Ícones (ou Som) › **Trazer do Windows 3.1**, e apontar a pasta `WINDOWS`, os disquetes de instalação, as imagens deles (`.img`)
ou um `.zip`, `.7z` ou `.iso` com isso. Os arquivos são copiados para `~/.local/share/w31/win31`, lidos como dados e nunca
executados. Dali em diante cada ícone pode ser trocado à mão, inclusive o de qualquer programa, em Propriedades › Mudar.

## Gerenciador de Arquivos

No grupo Principal, ou Super+E. As janelas, a árvore, as unidades e as teclas (F7 move, F8 copia, Tab troca de lado) são
as de 1992. O resto é de hoje: miniaturas, lixeira com restaurar e desfazer, voltar e avançar, busca por nome e conteúdo, renomear
em lote, zip/tar/7z, unidades de rede (`\\servidor\pasta`, sftp, ftp, WebDAV), favoritos, recentes, pen drives e
arrastar entre programas. Os favoritos são os mesmos do Nautilus (`~/.config/gtk-3.0/bookmarks`), e o "mostrar na
pasta" do navegador abre aqui.

## Manuais

`man w31` é o ponto de partida: teclas, mouse e a lista das outras páginas. Há uma para cada programa, inclusive os que a sessão chama
sozinha, e duas para a configuração: `man w31.ini` e `man w31-wm.ini`. Estão em português e em inglês, conforme o idioma da sessão.

## Configurar

Tudo em `~/.config/w31/` (o Painel de Controle escreve quase tudo):

- `wm.ini` — cores, papel de parede, `zoom`, `smooth-fonts`, `animation`, atalhos, menu do fundo, `[input]`
- `colors.ini`, `schemes.ini`, `pointer.ini` — cores em uso, esquemas salvos, cores do ponteiro
- `displays.ini`, `night.ini`, `power.ini`, `session.ini` — monitores, luz noturna, bloqueio e suspensão, idioma
- `saver.ini`, `sounds.ini`, `icons.ini`, `mines.ini` — protetor de tela, sons, ícones trocados, recordes do Campo Minado
- `bar.ini` — atalhos da barra (ou botão direito nela › Personalizar), formato do relógio, notificações
- `fileman.ini` — visões, janelas abertas e servidores do Gerenciador de Arquivos
- `../w31-mimeapps.list` — programas padrão desta sessão
- `progman.ini` — os grupos (o próprio Gerenciador de Programas escreve)
- `env` — variáveis da sessão (as do seu `~/.bash_profile` também valem): `W31_THEME=0` desliga o cinza nos apps, `W31_IDLE=900` são os segundos até bloquear, se `power.ini` não disser outra coisa (0 desliga), `XKB_DEFAULT_LAYOUT=…`
- `autostart` — executável chamado ao entrar
- `lock` — executável que substitui o swaylock

## Limites conhecidos

- Aplicativos GTK 4/libadwaita e GTK 3 ficam cinza com relevo, mas continuam sendo eles mesmos. Telegram e OBS usam os próprios temas.
- Ao abrir programas GTK por um terminal aparecem linhas "Mapped file … as a resource overlay": é o tema, e é inofensivo.

## Onde fica cada coisa

| Pasta | O que tem |
|---|---|
| `src/wm` | O window manager: janelas, desktops, visão geral, animações, gestos, atalhos e o socket do `w31ctl` |
| `src/progman`, `src/fileman`, `src/control` | Gerenciador de Programas, Gerenciador de Arquivos, Painel de Controle (um arquivo por assunto) |
| `src/bar` | A barra e o que ela serve: notificações, bandeja, bateria, volume e brilho, tampa, luz noturna, pedidos de tela acesa |
| `src/saver`, `src/mines`, `src/share` | Protetores de tela, Campo Minado, a janela de compartilhar |
| `src/common` | A biblioteca comum: desenho, menus, diálogos, janelas internas (MDI), ícones, leitura dos arquivos do Windows 3.1 |
| `man/` | Os manuais em inglês; os em português estão em `man/pt` |
| `session/` | Os scripts da sessão: entrada, bloqueio, tema dos programas GTK e Qt, sons, foto da tela |
| `data/`, `tools/` | Ícones, sons, temas e padrões de fábrica; os programas que geram os ícones e os sons |
| `protocol/` | Os protocolos Wayland do river e do wlroots |
| `video/` | Os scripts que gravam e montam o vídeo de apresentação |
| `packaging/` | O RPM e a correção do xdg-desktop-portal-wlr |
| `tests/`, `vm/` | As suítes e as máquinas virtuais onde elas rodam |

Os comentários do código estão em português. Cada texto da interface é escrito nas duas línguas no mesmo lugar: `_("Open", "Abrir")`.

## Testes

Toda mudança vem com teste. `meson test -C build` roda os que não precisam de tela, e gerar o RPM também os roda: se um falhar, não
sai pacote. Os outros usam o desktop de verdade, com teclado e mouse, em máquinas virtuais descartáveis:

```sh
vm/setup.sh                 # uma vez: baixa o Fedora e prepara o disco das VMs
NOGL=1 vm/run.sh 0 1 2      # liga três
NOGL=1 tests/run.sh         # compila, instala e roda tudo
vm/stop.sh
```

O passo a passo, o que cada suíte cobre e como escrever uma nova estão em [docs/testing.pt-BR.md](docs/testing.pt-BR.md).

Não é afiliado à Microsoft nem usa arte dela: todos os ícones e desenhos foram refeitos.

GPL-3.0-or-later. Os protocolos em `protocol/` têm as licenças indicadas em cada arquivo.
