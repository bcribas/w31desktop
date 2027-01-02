# Histórico

[English](HISTORY.md) · **Português**

O projeto entrou no git em 28 de dezembro de 2026, já no pacote 0.1.0-7. Este arquivo conta o que veio antes: o que foi pedido, o que
foi decidido e o que se aprendeu, na ordem em que aconteceu. Daqui em diante, quem conta é o `git log`. A lista curta de cada pacote
está no `%changelog` de `packaging/w31.spec`.

O código, os testes e os textos foram escritos pelo Claude (Claude Code), a partir dos pedidos, das decisões e do uso diário do autor.

| Quando | Pacote | O que entrou |
|---|---|---|
| 22/12 | — | Pesquisa, protótipo descartável e proposta |
| 23/12, madrugada | 0.1.0-1 | Window manager, Gerenciador de Programas, barra, notificações, visão geral, bloqueio, compartilhamento de tela |
| 23/12, manhã | 0.1.0-2 | Painel de Controle, Gerenciador de Arquivos, arranjos de janelas |
| 23/12, noite | 0.1.0-3 | Tampa do laptop |
| 24/12, madrugada | 0.1.0-4 | Bateria, botão de ligar, protetores de tela, sons, Campo Minado, ícones e sons originais, a surpresa |
| 24/12, meio-dia | 0.1.0-5 | As 9 notas do primeiro uso num laptop: tamanho, gestos, animações, menus |
| 24/12, tarde | 0.1.0-6 | Animação de minimizar, Ptyxis, senhas do gpg, programas padrão, consumo de energia |
| 27/12, noite | 0.1.0-7 | As 8 notas do segundo uso: avisos, volume e brilho, vídeos, desktop no meio, foto da tela |

## 22 de dezembro: a ideia

O pedido: a interface do Windows 3.11, "com o gerenciador de janelas simples e o program manager", num Linux de hoje. Precisava
compartilhar a tela pelo navegador e pelo OBS, ter vários desktops, uma tela com todos eles e notificações. E, antes de sair fazendo,
pensar em como, tirar dúvidas e testar em máquina virtual.

Foram comparados uma extensão do GNOME, o KWin, o XFCE, o labwc com tema e um compositor próprio. Ficou o
[river](https://codeberg.org/river/river): nele o compositor e o window manager são processos separados, e só o segundo precisava ser
escrito. Um protótipo descartável mostrou que o que poderia derrubar a ideia funcionava: moldura em qualquer programa, tela
compartilhada no Firefox, no Chromium e no OBS, desktops ao vivo na visão geral, e o window manager podendo cair sem levar os programas.
A comparação está na [proposta](docs/proposal.pt-BR.md).

Decisões do autor, que continuam valendo:

- Moldura e Gerenciador de Programas fiéis ao 3.1; os programas GTK e Qt ganham um cinza aproximado.
- Relógio, volume, rede e atalhos numa **barrinha móvel**, como a que o Microsoft Office instalava no Windows 3.1. Não uma barra fixa.
- Fechar o Gerenciador de Programas encerra a sessão, com confirmação.
- Pixels do tamanho original, com opção de ampliar.
- Desktops dinâmicos: são de 10 a 12 no pico, e a visão geral tem de dar conta.
- C, sobre o river sem modificação.
- Uso pessoal, talvez público um dia: nada de arte nem de nomes da Microsoft.

## 23 de dezembro: 0.1.0-1 a 0.1.0-3

**0.1.0-1.** O desktop inteiro de pé. As janelas de grupo do Gerenciador de Programas são desenhadas por ele mesmo (o Wayland não deixa
pôr uma janela comum dentro de outra), com a mesma função que desenha a moldura das janelas de fora. Achado no caminho: o
xdg-desktop-portal-wlr 0.9.0 cai, às vezes, ao encerrar um compartilhamento; a correção de uma linha está em `packaging/`.

**0.1.0-2.** O grupo Principal, com o que faltava para não precisar voltar ao GNOME: um Painel de Controle (cores, atalhos, impressoras,
rede e o resto) e um Gerenciador de Arquivos com as janelas e as teclas de 1992 e os recursos do Nautilus. Entraram os atalhos para
arranjar as janelas. Regra que ficou: aparência, teclas e programas padrão valem só nesta sessão, e o GNOME continua como estava.

**0.1.0-3.** Antes de instalar num laptop, a pergunta: e se fechar a tampa? O systemd já suspendia, mas com monitor externo a tela de
dentro ficaria acesa, com janelas presas nela. A escolha do que fazer foi para Energia.

## 24 de dezembro: 0.1.0-4 a 0.1.0-6

**0.1.0-4.** De uma lista de ideias para trazer o clima de volta, o autor escolheu os protetores de tela, o Campo Minado, os sons, a
opção de usar ícones e sons de uma cópia própria do Windows 3.1, e a surpresa escondida; e, para o laptop, a bateria e a pergunta no
botão de ligar. Ficaram de fora a Paciência, o Prompt do MS-DOS e os Acessórios.

Daqui vem a regra do projeto: **toda mudança traz um teste, que fica e roda nas versões seguintes**. Os primeiros testes completos acharam
15 pares de botões com a mesma letra de Alt, um Enter que reabria a janela anterior, e restos de uma sessão caída atrapalhando a seguinte.
Desde então cada diálogo confere a si mesmo durante os testes, nas duas línguas.

**0.1.0-5.** O primeiro uso num laptop de verdade rendeu nove notas:

| Nota | O que mudou |
|---|---|
| O duplo clique na caixa de controle nem sempre fechava | Alvo maior, e o segundo clique tolera um desvio |
| Menus e listas só fechavam escolhendo algo ou com Esc | Fecham ao clicar fora ou de novo no mesmo lugar |
| Interface pequena e serrilhada | De 100% a 400%, na hora, com letras suaves |
| Mudar uma configuração mandava as janelas para o desktop 1 | A configuração é relida sem reiniciar nada, e um window manager novo devolve cada janela ao seu desktop |
| Faltavam gestos no touchpad | Três dedos trocam de desktop e abrem a tela com todos |
| "Sobre" dos programas GNOME ilegível | Tema corrigido, também no modo escuro |
| Só parte da barra mudava de tamanho | Muda inteira |
| Faltavam animações | Ao trocar de desktop, abrir a tela de desktops, maximizar e encostar; dá para desligar |
| Faltavam quartos de tela e um arranjo de tudo | Super+Ctrl+U/I/J/K, e Super+T mostra tudo o que não está minimizado |

**0.1.0-6.** Pedidos do uso diário: a animação de minimizar, "o Windows 3.11 fazia isso"; o Ptyxis, que ignorava o compose e em que a
barra de título nem sempre respondia; o gpg, que esquecia a senha depressa; o programa preferido, que não valia no `xdg-open`; e um ícone
minimizado que caía em cima do Gerenciador de Programas. O problema do Ptyxis era nosso: os programas GNOME têm uma borda
invisível em volta, que cobria a nossa barra de título.

Veio também o pedido de medir o consumo, porque o ambiente "precisa ser o mais leve possível para não gastar energia gerenciando as janelas à
toa". Saíram uma leitura da bateria a cada 20 segundos, avisos que acordavam o processador sem parar, o touchpad lido mesmo com os
gestos desligados e as miniaturas que nunca descansavam. A tabela está no [README](README.pt-BR.md#consumo-de-energia), e um teste
falha se algo voltar a gastar à toa.

Um terminal próprio, com várias janelas dentro de uma, foi pensado e adiado: fica o Ptyxis.

## 27 de dezembro: 0.1.0-7

O segundo uso no laptop rendeu oito notas:

| Nota | O que mudou |
|---|---|
| Executar não procurava em `~/.local/share/applications` | Procura, com subpastas, e também por palavra-chave. A sessão passou a carregar o perfil de login, como o GNOME, e com ele `~/.local/bin` |
| A foto da tela não dava sinal | Som e clarão; e aviso, se falhar |
| Os avisos se acumulavam | A lista se limpa sozinha |
| O volume mudava sem retorno | Barra com a porcentagem e um som curto |
| O brilho também | A mesma barra, sem som; e nunca chega a zero |
| O protetor entrava no meio de um vídeo | Quem pede para a tela não apagar é atendido |
| Não dava para abrir um desktop entre dois | Super+N, Super+Shift+N, menus, ou soltar a janela no vão |
| Uma configuração retrô para o foot | `docs/foot.ini`, só como recomendação |

Os testes acharam mais dois defeitos: um programa desinstalado e instalado de novo não voltava ao Gerenciador de Programas, e as
teclas de volume ficavam mudas entre atualizar o pacote e sair da sessão.

## 28 a 30 de dezembro: 0.1.0-8 a 0.1.0-11

A 0.1.0-8 trouxe o repositório e a documentação em inglês. A 0.1.0-9 fez valer a frequência escolhida em Monitores, e foi a primeira publicada.
Um dia de uso num computador de mesa, com monitor por HDMI e mouse Bluetooth, rendeu mais cinco notas, atendidas na 0.1.0-10:

| Nota | O que mudou |
|---|---|
| As janelas escapam da tela ao arrastar | A borda segura um pouco, e passa quem insiste. Com o ponteiro na borda, uma moldura mostra a metade ou o quarto em que a janela vai encaixar |
| O foot não cola imagem no Claude Code | Cola, com Ctrl+V; é o Ptyxis que aceita também Ctrl+Shift+V, por acaso. A configuração recomendada diz isso, e usa um `TERM` que todo computador conhece |
| Alt+Tab passa pelas minimizadas | Não passa mais, nem o Alt+Esc. Uma borda mostra para onde vai o foco |
| Depois do bloqueio, o monitor volta a 59 Hz | O monitor se desconecta ao dormir. O arranjo guardado era pedido antes de ele estar pronto; agora espera, e insiste |
| O window manager parou de responder ao mouse | O mouse Bluetooth dormiu e voltou como outro aparelho, e nós continuávamos ouvindo o antigo. Valia também para os nossos programas e os protetores |

E, com a 0.1.0-10 instalada, mais duas, atendidas na 0.1.0-11:

| Nota | O que mudou |
|---|---|
| O foot na barra não abre uma janela nova a cada clique | A barra ia até a janela já aberta. Nos terminais, agora cada clique abre mais uma; nos outros programas continua como era |
| `foot top` escreve um aviso sobre `xdg-toplevel-icon` | É do foot, por algo que o river não tem, e não atrapalha nada. O README mostra como calá-lo |

## 1º de janeiro de 2027: 0.1.0-12 e 0.1.0-13

O monitor, ao apagar por inatividade, acendia de novo uns segundos depois, com o protetor de tela. É o mesmo monitor que se desconecta ao
dormir: quando volta, para o river é um monitor novo, e monitor novo nasce aceso. Apagar outra vez não resolveria, porque o instante de
sinal já o acorda. Agora o window manager segura a resposta que o river espera para ligá-lo, até alguém tocar no teclado ou no mouse.

Depois, os manuais: uma página para cada programa, duas para os arquivos de configuração e uma para começar, `man w31`. Foram escritos a
partir do que o código aceita, não do README, e daqui em diante um teste compara os dois: toda opção, ação, atalho, chave de configuração
e variável tem de estar lá, nas duas línguas, e nada que já não exista.

## 2 de janeiro de 2027: 0.1.0-14

A sessão caiu, e a culpa era da 0.1.0-12. Enquanto o window manager segura a resposta que acenderia a tela, o river não tira da lista dele os
monitores que se foram. Uma desconexão não fazia mal; naquele dia o monitor se desconectou mais duas vezes no escuro, e o aviso seguinte foi
posto num monitor que já não existia, e aí o river aborta. Agora o window manager deixa uma janela vazia, que nunca aparece, em cada monitor que
mantém apagado. O river a fecha no instante em que o monitor some, e esse é o sinal para deixá-lo limpar a lista e segurar de novo, sem acender
nada. Os nossos avisos também passaram a esperar que haja um monitor.

O teste escrito para isso achou uma segunda queda: com um aviso na tela quando o monitor sumia, o aviso seguinte derrubava a barra.

## O que se aprendeu

- **Nada de relógio interno.** Nenhum processo que fica aberto usa temporizador periódico: um alarme só, para a próxima coisa que vence.
- **Nada de gdk-pixbuf em processo que fica aberto.** No Fedora ele carrega as imagens pela glycin, que passa a acordar duas vezes por
  segundo para sempre. As miniaturas são feitas num processo que termina.
- **O river só conta os gestos à janela debaixo do ponteiro.** Por isso o window manager lê o touchpad por conta própria.
- **Um inibidor de ociosidade no Wayland precisa de uma superfície na tela.** O da barra serve para todos os programas que pedem por
  D-Bus, e é solto quando a tela é trancada.
- **Depois de atualizar, a barra é a antiga e o window manager pode ser o novo.** O que um manda ao outro tem de funcionar com a versão
  anterior do outro lado.
- **Aparelhos vão e voltam.** Um mouse sem fio que dorme, ou um monitor que apaga, some para o Wayland e volta como outro objeto. Tudo o que
  se guardou do antigo tem de ser pedido de novo.
- **O river só liga um monitor novo depois da resposta do window manager**, e a espera por ela não tem prazo. Trancar a tela e perceber que
  alguém voltou não dependem disso.
- **O river não aceita contribuições nem relatos de defeito feitos com IA.** Nada daqui deve ser mandado para lá.

## O que ainda não foi visto em equipamento de verdade

Os testes usam aparelhos simulados: touchpad, tampa, bateria, brilho, Wi‑Fi e Bluetooth. Os ícones e sons originais só foram testados com
arquivos fabricados no mesmo formato. O consumo foi medido em máquina virtual, sem placa de vídeo.

## Fontes consultadas

Ficaram fora do repositório o protótipo e estas fontes, usadas para estudo ou como referência visual (o commit é o da cópia consultada):

| Projeto | Commit |
|---|---|
| [river](https://codeberg.org/river/river), e a [wiki](https://codeberg.org/river/wiki) | `2ea74a2`, `39e6b04` |
| [tinyrwm](https://codeberg.org/river/tinyrwm) | `c3aceb3` |
| [labwc](https://github.com/labwc/labwc) | `907c695` |
| [xdg-desktop-portal-wlr](https://github.com/emersion/xdg-desktop-portal-wlr) | `670b588` |
| [progman](https://github.com/jcs/progman) | `696aedc` |
| [FROG](https://github.com/arthurchoung/FROG), [HOTDOG](https://github.com/arthurchoung/HOTDOG) | `45ffce0`, `4c7ce3d` |
