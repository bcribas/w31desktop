#!/bin/bash
# Copia o projeto para a(s) VM(s) e compila em ~/w31/build (com ASan+UBSan): vm/sync.sh [0 1 2]
cd "$(dirname "$0")/.."
for n in ${@:-${W31VM:-0}}; do
	tar c --exclude=./.git --exclude=./refs --exclude=./vm --exclude=./spike --exclude=./docs --exclude=./tests/out --exclude=./packaging/out --exclude=./video/bruto . | W31VM=$n vm/ssh.sh 'mkdir -p w31 && tar x -C w31 && cd w31 && { [ -d build ] || meson setup build -Db_sanitize=address,undefined -Dprefix=/usr >/dev/null; } && ninja -k 0 -C build 2>&1 | grep -E "[Ee]rror|warning|undefined|FAILED|note:|stopped" | grep -v "^cc " | head -60; ls -la ~/w31/build/w31-wm' | sed "s/^/vm$n: /" &
done; wait
