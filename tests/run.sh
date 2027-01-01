#!/bin/bash
# Compila, reinicia a sessao e roda os testes, dividindo as suites entre as VMs ligadas.
#   tests/run.sh            todas        tests/run.sh wm1 bar1     so essas
# (a vm3 fica de fora: e o Fedora limpo, para o pacote)
# net1 (Wi-Fi simulado e CUPS) e fm3 (pastas de rede) ficam para rodar a parte: pedem pacotes a mais na VM.
# wm2 logo depois de wm1, de proposito: um estado que sobra de um clique para o outro ja escapou de cada suite sozinha
# lid1 e pwr1 suspendem e reiniciam a VM: por ultimo.
# Saida completa de cada suite em tests/out/<suite>.log; na tela so falhas e o resumo.
cd "$(dirname "$0")/.."; mkdir -p tests/out
suites=(${@:-share1 pm1 wm1 wm2 lock1 ov12 bar1 bar2 bar3 wm3 edge1 alt1 win1 menu1 anim1 anim2 min1 min2 gest1 zoom1 dark1 xdpw1 theme1 csd1 gpg1 xdg1 power1 out1 obs1 keys1 ctl1 ctl2 ctl3 mon2 fm1 fm2 bat1 snd1 osd1 shot1 note1 awake1 ins1 exec1 foot1 imp1 man1 mines1 pm2 sav1 hot1 off1 mouse1 conf1 ses1 dflt1 en1 pt1 edge2 lid1 pwr1}); vms=()
for f in vm/vm[0-2].pid; do kill -0 "$(cat $f 2>/dev/null)" 2>/dev/null && vms+=(${f//[^0-9]/}); done
[ -n "$VMS" ] && vms=($VMS) # VMS="1" tests/run.sh net1: so nessa
[ ${#suites[@]} -lt ${#vms[@]} ] && vms=(${vms[@]:0:${#suites[@]}})
vm/sync.sh ${vms[@]} | grep -v -- '-rwx'
W31VM=${vms[0]} vm/ssh.sh 'cd ~/w31 && meson test -C build --print-errorlogs 2>&1' > tests/out/unit.log; grep -aE '^ *[0-9]+/[0-9]+|FALHOU|ERROR: Addr' tests/out/unit.log | cut -c1-150 # os que nao precisam de tela
q=$(mktemp -p tests/out fila.XXXX); printf '%s\n' "${suites[@]}" > $q
for n in ${vms[@]}; do (
	export W31VM=$n
	timeout 100 vm/ssh.sh 'bash ~/w31/tests/guest-session.sh' > tests/out/sessao$n.log 2>&1
	grep -q '^desk ' tests/out/sessao$n.log || { echo "vm$n: a sessao nao subiu"; cat tests/out/sessao$n.log; exit; }
	while t=$(flock $q sh -c "head -1 $q; sed -i 1d $q") && [ -n "$t" ]; do
		s=$SECONDS; timeout $(sed -n 's/^# limite: \([0-9]*\).*/\1/p' tests/$t.py | grep . || echo 170) python3 tests/$t.py > tests/out/$t.log 2>&1; r=$?
		{ echo "== $t (vm$n, $((SECONDS - s))s): $(grep -c '^ok ' tests/out/$t.log) ok, $(grep -c '^FALHOU' tests/out/$t.log) falhas$([ $r -gt 1 ] && echo " SAIU COM $r")"; grep -A3 '^FALHOU\|Traceback\|Error' tests/out/$t.log; grep '^CPU' tests/out/$t.log; } | cat
	done ) & done; wait; rm -f $q
