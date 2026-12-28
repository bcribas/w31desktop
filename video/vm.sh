#!/bin/bash
# Prepara uma VM so para o video: video/vm.sh N h|v [en] (o N tem de ser diferente das VMs de teste)
cd "$(dirname "$0")/.."; export W31VM=$1
vm/run.sh $1; vm/sync.sh $1 >/dev/null
vm/ssh.sh 'P="wf-recorder fastfetch glibc-langpack-pt firefox-langpacks"; echo '$([ "$3" = en ] && echo en_US || echo pt_BR)'.UTF-8 > ~/w31-lingua; rpm -q $P >/dev/null || sudo dnf -y install $P >/dev/null 2>&1; mkdir -p ~/v'
tar c docs/foot.ini video/*.sh video/*.py video/pagina.html video/bruto/Fotos | vm/ssh.sh 'rm -rf ~/casa ~/ff; tar x -C w31'
vm/ssh.sh "W31_BUILD=build-rel bash ~/w31/tests/guest-session.sh >/dev/null 2>&1; bash ~/w31/video/palco.sh $2 $3"
