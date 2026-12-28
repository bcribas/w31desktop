#!/bin/bash
# Desliga as VMs de teste que estiverem ligadas, ou so as pedidas: vm/stop.sh [0 1 2]
cd "$(dirname "$0")"
for n in ${@:-$(ls vm?.pid 2>/dev/null | tr -dc "0-9\n")}; do f=vm$n.pid; [ -f $f ] || continue; kill -0 $(cat $f) 2>/dev/null || continue; W31VM=$n ./ssh.sh 'sudo poweroff'; for i in $(seq 40); do kill -0 $(cat $f 2>/dev/null) 2>/dev/null || break; sleep .5; done; echo "vm$n desligada"; done
