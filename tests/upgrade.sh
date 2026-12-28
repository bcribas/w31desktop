#!/bin/bash
# O pacote num Fedora limpo (a VM 3, refeita a cada vez): instala, entra na sessao, atualiza com tudo aberto e entra de novo.
#   tests/upgrade.sh novo.rpm               so a instalacao
#   tests/upgrade.sh novo.rpm antigo.rpm    do antigo para o novo
cd "$(dirname "$0")/.."; new=$1 old=$2; [ -f "$new" ] && { [ -z "$old" ] || [ -f "$old" ]; } || { sed -n '2,4s/^# \?//p' "$0"; exit 2; }
kill -0 "$(cat vm/vm3.pid 2>/dev/null)" 2>/dev/null && { echo "a VM 3 esta ligada: vm/stop.sh primeiro"; exit 2; }
rm -f vm/d3.qcow2 vm/known_hosts3 vm/ssh3.ctl; export W31VM=3; mkdir -p tests/out
BASE=base.qcow2 vm/run.sh 3
vm/ssh.sh 'cat > novo.rpm' < "$new"; [ -z "$old" ] || vm/ssh.sh 'cat > antigo.rpm' < "$old"
vm/ssh.sh 'bash -s' < tests/upgrade-guest.sh | tee tests/out/upgrade.log
vm/ssh.sh 'sudo poweroff' </dev/null; for i in $(seq 60); do kill -0 "$(cat vm/vm3.pid 2>/dev/null)" 2>/dev/null || break; sleep .5; done
n=$(grep -c '^FALHOU' tests/out/upgrade.log); echo "$n falha(s)"; grep -q '^fim$' tests/out/upgrade.log || { echo "parou no meio"; exit 1; }; [ "$n" = 0 ]
