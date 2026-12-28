#!/bin/bash
# Sobe as VMs de teste (Fedora 45): vm/run.sh [0 1 2]. Cada uma e' uma camada (dN.qcow2) sobre disk.qcow2, que NAO deve mais ser ligada direto.
# BASE=base.qcow2 vm/run.sh 3: um Fedora recem-instalado, para testar o pacote
# SSH: W31VM=N vm/ssh.sh   Tela: vncviewer 127.0.0.1:593(1+N)   Desligar: vm/stop.sh
cd "$(dirname "$0")"
# NOGL=1: sem usar a GPU do host (quando ela esta ocupada); a sessao tem de rodar com WLR_RENDERER=pixman
if [ -n "$NOGL" ]; then gpu=(-device virtio-vga,xres=1600,yres=1000 -display none); else gpu=(-device virtio-vga-gl,xres=1600,yres=1000 -display egl-headless,rendernode=/dev/dri/renderD128); fi
for n in ${@:-0}; do
	[ -f vm$n.pid ] && kill -0 "$(cat vm$n.pid)" 2>/dev/null && { echo "vm$n ja ligada"; continue; }
	[ -f d$n.qcow2 ] || qemu-img create -q -f qcow2 -b ${BASE:-disk.qcow2} -F qcow2 d$n.qcow2 ${BASE:+20G}
	setsid nohup qemu-system-x86_64 -name w31vm$n -machine q35,accel=kvm -cpu host -smp 6 -m 5G \
	  -drive file=d$n.qcow2,if=virtio,cache=writeback -drive file=seed.iso,if=virtio,format=raw,readonly=on \
	  "${gpu[@]}" -vnc 127.0.0.1:$((31 + n)) \
	  -device qemu-xhci -device usb-tablet -device usb-kbd \
	  -nic user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:$((2231 + n))-:22 \
	  -qmp unix:qmp$n.sock,server,nowait -serial file:serial$n.log -pidfile vm$n.pid >qemu$n.log 2>&1 </dev/null &
done
wait_ssh() { for i in $(seq 60); do W31VM=$1 ./ssh.sh -o ConnectTimeout=2 true 2>/dev/null && return; sleep 1; done; echo "vm$1 nao respondeu"; }
for n in ${@:-0}; do wait_ssh $n & done; wait $(jobs -p | tail -n ${#@}) 2>/dev/null
