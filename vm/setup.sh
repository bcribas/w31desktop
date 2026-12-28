#!/bin/bash
# Cria do zero o disco das VMs de teste: vm/setup.sh. Uma vez so; depois e' vm/run.sh que as liga.
#   base.qcow2   o Fedora Cloud como veio (baixado e conferido aqui). A VM 3 parte dele, para testar o pacote num sistema limpo
#   disk.qcow2   o mesmo com tudo o que as suites usam (vm/provision.sh). As VMs 0 a 2 sao camadas sobre ele
# Precisa de KVM, qemu-system-x86, qemu-img, genisoimage, openssh e curl; de uns 3 GB de download e 15 GB livres.
# As VMs so escutam em 127.0.0.1, e so entra nelas quem tem a chave criada aqui (vm/key, fora do git).
set -e; cd "$(dirname "$0")"
IMG=Fedora-Cloud-Base-Generic-45-1.4.x86_64.qcow2
URL=${URL:-https://download.fedoraproject.org/pub/fedora/linux/releases/45/Cloud/x86_64/images}/$IMG
SUM=50bdc5e70f6a24f540932d15411c1c6ae9fcfa40fb990d876d83c5cc823b2ad0

[ -e disk.qcow2 ] && { echo "vm/disk.qcow2 ja existe. Para refazer, apague vm/disk.qcow2 e as camadas vm/d[0-9].qcow2"; exit 1; }
for c in qemu-system-x86_64 qemu-img ssh-keygen curl; do command -v $c >/dev/null || falta+=" $c"; done
for iso in genisoimage mkisofs xorrisofs ""; do command -v "$iso" >/dev/null && break; done; [ "$iso" ] || falta+=" genisoimage"
[ -w /dev/kvm ] || falta+=" acesso-a-/dev/kvm"
[ -z "$falta" ] || { echo "falta:$falta"; echo "no Fedora: sudo dnf install qemu-system-x86 qemu-img genisoimage openssh-clients curl"; exit 1; }

if [ ! -e base.qcow2 ]; then
	echo "== baixando $IMG"
	curl -L --fail -C - --retry 5 --retry-all-errors --speed-limit 100000 --speed-time 20 -# -o base.part "$URL" # parou no meio: retoma de onde estava
	echo "$SUM  base.part" | sha256sum -c --quiet || { echo "a imagem baixada nao confere com a soma do Fedora: apague vm/base.part e tente de novo"; exit 1; }
	mv base.part base.qcow2; chmod a-w base.qcow2
fi

[ -e key ] || ssh-keygen -q -t ed25519 -N '' -C vm -f key
cat > user-data <<E
#cloud-config
users:
  - name: dev
    sudo: ALL=(ALL) NOPASSWD:ALL
    shell: /bin/bash
    lock_passwd: true
    ssh_authorized_keys:
      - $(cat key.pub)
E
printf 'instance-id: w31-testes\nlocal-hostname: win31vm\n' > meta-data
$iso -quiet -output seed.iso -volid cidata -joliet -rock user-data meta-data

echo "== instalando os programas (alguns minutos; o andamento fica em vm/provision.log)"
rm -f d9.qcow2 known_hosts9
NOGL=1 BASE=base.qcow2 ./run.sh 9
tar c -C ../packaging build-xdpw.sh xdpw-retry-timer.patch | W31VM=9 ./ssh.sh 'mkdir -p xdpw && tar x -C xdpw'
W31VM=9 ./ssh.sh 'bash -s' < provision.sh > provision.log 2>&1 && ok=1 || ok=
tail -n 3 provision.log
W31VM=9 ./ssh.sh 'sudo poweroff' || true
for i in $(seq 120); do kill -0 "$(cat vm9.pid 2>/dev/null)" 2>/dev/null || break; sleep .5; done
[ "$ok" ] || { echo "nao deu certo: veja vm/provision.log e rode de novo (a imagem ja baixada e' aproveitada)"; exit 1; }
rm -f known_hosts9 qmp9.sock serial9.log qemu9.log
mv d9.qcow2 disk.qcow2; chmod a-w disk.qcow2
echo "pronto. Agora: NOGL=1 vm/run.sh 0 1 2 && NOGL=1 tests/run.sh"
