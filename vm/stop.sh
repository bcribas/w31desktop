#!/bin/bash
# Desliga as VMs de teste que estiverem ligadas
cd "$(dirname "$0")"
for f in vm?.pid; do [ -f $f ] || continue; n=${f//[^0-9]/}; kill -0 $(cat $f) 2>/dev/null || continue; W31VM=$n ./ssh.sh 'sudo poweroff'; for i in $(seq 40); do kill -0 $(cat $f 2>/dev/null) 2>/dev/null || break; sleep .5; done; echo "vm$n desligada"; done
