#!/bin/bash
# Gera o RPM dentro de uma VM de teste (padrao: a 0), que ja tem as dependencias, e o traz para packaging/out/. No computador nao precisa instalar nada.
# O rpmbuild roda os testes sem tela: se um falhar, nao sai pacote.
set -e -o pipefail; cd "$(dirname "$0")/.."; export W31VM=${W31VM:-0}; mkdir -p packaging/out
f=$(tar cz meson.build src protocol data session man tests/unit LICENSE README.md README.pt-BR.md packaging/w31.spec packaging/build-rpm.sh |
	vm/ssh.sh 'rm -rf ~/rpmb; mkdir ~/rpmb; cd ~/rpmb; tar xz; bash packaging/build-rpm.sh > ~/rpmb.log 2>&1 || { tail -20 ~/rpmb.log; find ~/rpmb -name testlog.txt -exec grep -aE "FALHOU|Error" {} +; exit 1; } >&2; ls packaging/out')
vm/ssh.sh "cat ~/rpmb/packaging/out/$f; rm -rf ~/rpmb" </dev/null > "packaging/out/$f.part"; mv "packaging/out/$f.part" "packaging/out/$f"; ls -l "packaging/out/$f"
