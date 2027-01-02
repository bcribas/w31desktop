# Testes

[English](testing.md) · **Português**

A regra do projeto: **toda mudança traz um teste, que fica e roda nas versões seguintes**. São duas camadas:

| Camada | Onde roda | O que confere |
|---|---|---|
| Sem tela (`tests/unit`) | No computador, na VM e ao gerar o RPM | Leitura de arquivos, inclusive estragados de propósito; regras do Campo Minado; bateria; protetores; configuração dos monitores; scripts da sessão; se ícones, sons, textos, atalhos e documentação combinam entre si; se os manuais contam tudo o que os programas aceitam |
| Com tela (`tests/*.py`) | Em máquinas virtuais | O desktop de verdade, usado com teclado e mouse, com os programas de todo dia abertos |

Nada das suítes de tela mexe no seu computador: elas compilam, instalam e reiniciam a sessão dentro das VMs, que só escutam em `127.0.0.1`.

## Em resumo

```sh
vm/setup.sh                 # uma vez so
NOGL=1 vm/run.sh 0 1 2      # liga tres VMs
NOGL=1 tests/run.sh         # tudo; ou so algumas: tests/run.sh wm1 bar1
vm/stop.sh                  # desliga todas; ou só algumas: vm/stop.sh 0 1
```

## Os testes sem tela

Com as dependências do [README](../README.pt-BR.md#instalar-fedora-45) instaladas:

```sh
meson setup build && meson test -C build --print-errorlogs
```

Para procurar erros de memória ao mesmo tempo (precisa de `libasan` e `libubsan`), `meson setup build -Db_sanitize=address,undefined`. É
assim que eles rodam na VM.

## Preparar as VMs

O computador precisa de KVM e destes pacotes, uns 20 GB livres em disco e 5 GB de memória para cada VM ligada:

```sh
sudo dnf install qemu-system-x86 qemu-img genisoimage openssh-clients curl python3-pillow
vm/setup.sh
```

O `vm/setup.sh` baixa a imagem do Fedora Cloud 45, confere a soma, cria uma chave de SSH só para isso e instala na VM o que as suítes usam
(a lista está em `vm/provision.sh`). Leva uns
5 minutos, fora o download; se parar no meio, rode de novo. No fim, `vm/` tem:

| Arquivo | O que é |
|---|---|
| `base.qcow2` | O Fedora como veio. A VM 3 parte dele, para testar o pacote num sistema limpo |
| `disk.qcow2` | O mesmo, com tudo instalado. Não se liga direto: as VMs 0 a 2 são camadas sobre ele |
| `d0.qcow2`, `d1.qcow2`… | O que cada VM mudou. Pode apagar com a VM desligada: a próxima começa do zero |

Discos, chave e logs ficam fora do git.

## Rodar

| Comando | O que faz |
|---|---|
| `vm/run.sh 0 1 2` | Liga as VMs. Sem número, só a 0 |
| `tests/run.sh` | Compila nas VMs ligadas, roda os testes sem tela, reinicia as sessões e reparte as suítes entre elas |
| `tests/run.sh wm1 bar1` | Só essas suítes. A bateria inteira leva uns 13 minutos em três VMs |
| `VMS="1" tests/run.sh net1` | Só nessa VM |
| `vm/sync.sh 0` | Só copia e compila |
| `W31VM=1 vm/ssh.sh` | Entra na VM 1 (usuário `dev`, com `sudo` sem senha) |
| `vncviewer 127.0.0.1:5931` | Olha a tela da VM 0; a 1 é a `5932`, e assim por diante |

`NOGL=1` desenha sem a placa de vídeo do computador. É mais lento na tela, porém sempre igual, e é como as suítes são rodadas antes de cada
pacote. Sem ele, a VM usa a placa por virgl; vale rodar assim `share1`, `obs1` e `anim1` quando a mudança for de desenho ou de captura.

Uma suíte sozinha, sem recompilar nem reiniciar a sessão, enquanto se escreve: `W31VM=0 python3 tests/wm1.py`. O que o código tiver de novo
precisa ir antes para a VM: `vm/sync.sh 0 && W31VM=0 vm/ssh.sh 'bash ~/w31/tests/guest-session.sh'`.

## Ler o resultado

O `tests/run.sh` mostra uma linha por suíte e só as falhas:

```
== menu1 (vm1, 42s): 38 ok, 0 falhas
== osd1 (vm0, 44s): 22 ok, 3 falhas
FALHOU diminuir: 50%, com o som   (95, ['tick.wav'])
```

Entre parênteses, no fim, vai o que se encontrou no lugar do esperado. A saída completa fica em `tests/out/<suíte>.log`, a tela no instante de
cada falha em `tests/out/falhou-<suíte>-N.png`, e as fotos que a suíte tira pelo caminho em `tests/out/*.png`. Na VM, `~/w31.log` é o que a
sessão escreveu.

Toda suíte termina com duas verificações que não dependem dela: nenhum programa errou no uso da memória (tudo é compilado com ASan e UBSan)
nem no protocolo Wayland, e em nenhum diálogo aberto havia texto cortado, controle fora da janela ou letra de Alt repetida (`W31_FITS`).

As suítes contam com tela de 1600×1000 e interface em inglês; a `pt1` repete os diálogos em português.

## O que cada suíte cobre

| Suíte | Assunto |
|---|---|
| `wm1` `wm2` `wm3` | Janelas, teclado, menus, Lista de Tarefas, desktops, diálogos, tela cheia, X11 |
| `win1` `ins1` `ov12` | Onde as janelas ficam, metades e quartos; desktop novo entre dois; 12 desktops ao vivo |
| `edge1` `edge2` `alt1` | Arrastar até a borda da tela, com um monitor e com dois; Alt+Tab e Alt+Esc |
| `menu1` `zoom1` `anim1` `anim2` `min1` `min2` | Menus com o mouse, tamanho da interface, animações, minimizar e restaurar |
| `gest1` `keys1` | Gestos no touchpad (simulado), atalhos e arranjos |
| `pm1` `pm2` `exec1` | Gerenciador de Programas, Executar, trocar ícones, a surpresa |
| `fm1` `fm2` `fm3`* | Gerenciador de Arquivos; na `fm3`, pastas de rede e pen drive |
| `ctl1` `ctl2` `ctl3` `net1`* `mon2` `dflt1` | Painel de Controle; na `net1`, Wi‑Fi simulado e impressora; dois monitores; OK sem mexer não muda nada |
| `en1` `pt1` | Todos os diálogos em inglês e em português |
| `bar1` `bar2` `bar3` `note1` `osd1` `bat1` | Barra e os atalhos dela, notificações, volume e brilho, bateria (simulada) |
| `sav1` `lock1` `awake1` | Protetores, bloqueio, vídeo que não deixa a tela apagar |
| `share1` `xdpw1` `obs1` `shot1` | Compartilhar a tela no Firefox, no Chromium e no OBS; foto da tela |
| `theme1` `dark1` `csd1` `xdg1` `foot1` | Os programas dos outros: tema, modo escuro, moldura e acentos, programas padrão, a configuração do foot |
| `snd1` `imp1` `mines1` `gpg1` | Sons, trazer do Windows 3.1, Campo Minado, senhas do gpg e do ssh |
| `ses1` `conf1` `out1` | Quedas do river e do window manager, pasta de configuração trocada, monitor que some |
| `man1` | O que os manuais prometem na linha de comando: códigos de saída, saída do `w31ctl`, exemplos |
| `hot1` `off1` `mouse1` | O monitor e o único mouse que somem e voltam, como os que dormem; a tela apagada por inatividade continua apagada, e os avisos que chegam nesse meio tempo não atrapalham |
| `power1` | Parado, nada acorda o processador |
| `lid1` `pwr1` | Tampa e botão de ligar. Suspendem e reiniciam a VM: vão por último |

\* Fora da bateria, porque mexem na rede da VM inteira. Rode à parte: `VMS="1" tests/run.sh net1 fm3`.

Outras ferramentas, que não são suítes:

- `tests/consumo.py` refaz a tabela de consumo do README. Mede a versão otimizada, então antes:
  `W31VM=0 vm/ssh.sh 'W31_BUILD=build-rel bash ~/w31/tests/guest-session.sh'`.
- `tests/ctlshots.py` e `tests/fmshots.py` fotografam o Painel e o Gerenciador de Arquivos, para conferir a olho.
- `tests/capa.py` refaz a foto de capa dos READMEs, nas duas línguas.
- `tests/tela.py nome` fotografa o monitor da VM por fora, mesmo sem sessão aberta.

## Testar o pacote

```sh
packaging/build-in-vm.sh                                     # gera o RPM na VM 0 (com os testes sem tela) e o traz
tests/upgrade.sh packaging/out/w31-NOVO.rpm                  # instala num Fedora limpo e entra na sessao
tests/upgrade.sh packaging/out/w31-NOVO.rpm w31-ANTIGO.rpm   # do antigo para o novo, com programas abertos
```

O `tests/upgrade.sh` refaz a VM 3 a cada vez. Com os dois pacotes, confere que as janelas e os desktops ficam no lugar, que a barra antiga se
entende com o window manager novo, que a configuração da pessoa não muda, e que dá para sair e entrar de novo.

**Antes de cada versão:** suba o `Release` e escreva o `%changelog` em `packaging/w31.spec`; rode a bateria inteira, depois `net1` e `fm3`;
gere o pacote; e teste a atualização a partir da versão que está em uso.

## Escrever uma suíte

```python
# O que ela cobre, numa linha
# limite: 240 segundos          (so se passar de 170)
from lib import *
backup()                                                   # guarda ~/.config/w31 da VM
sh('killapps; w31ctl desktop 1; app a foot; app b foot; waitwin 2')  # um comando na VM, com as funcoes de tests/env.sh
try:
    key('meta_l-shift-n')                                  # teclado de verdade; click(x, y) e drag(...) sao o mouse
    s = wait(lambda s: s.cur == 2)                         # espera acontecer; s tem as janelas e o desktop atual
    check('a janela foi para um desktop so dela', sum(w.desk == 2 for w in s.wins) == 1, s)
    shot('minha-foto')
finally: sh('killapps'); restore()
finish()
```

Acrescente o nome dela à lista de `tests/run.sh`. O que não precisa de tela vai em `tests/unit`: funções em C na `base.c`, scripts da sessão na
`session.py`, coisas que têm de combinar entre si na `consist.py`.

Uma opção, ação, atalho, chave de configuração ou programa novo faz a `manual.py` falhar até que as páginas de `man/` e de `man/pt` falem dele.

O que já custou tempo:

- Espere pelo efeito (`wait`, `until`), não por um tempo fixo. As VMs dividem o processador.
- Confira o efeito de verdade (os pontos na tela, o arquivo gravado, o som que tocou), não só que o comando respondeu.
- Quem fica no ar segura a saída do `sh()`: `swaylock -f`, `wl-copy` e parecidos pedem `>/dev/null 2>&1`.
- Matar o swaylock com KILL deixa a VM trancada, como manda o protocolo. Para recomeçar, `guest-session.sh`.
- Um dispositivo de som recém-criado ainda recebe o volume que o PipeWire guardou. Espere assentar antes de medir.
- Cada suíte deixa a VM como achou: a seguinte pode ser qualquer uma.

## Se algo não vai

| Sintoma | O que fazer |
|---|---|
| `a sessao nao subiu` | O log aparece logo abaixo. Em geral não compilou: `vm/sync.sh 0` mostra os erros |
| `vmN nao respondeu` | Olhe `vm/qemuN.log` e `vm/serialN.log`. Porta ocupada (2231 + N) ou falta de memória são os casos comuns |
| Uma VM ficou esquisita | `vm/stop.sh`, apague `vm/dN.qcow2` e ligue de novo |
| Falha que aparece uma vez e some | Rode a suíte sozinha nas três VMs ao mesmo tempo. Se repetir em uma, é de verdade, no programa ou no teste |
