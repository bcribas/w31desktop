#!/bin/bash
# Folhas de contato das cenas gravadas: video/folha.sh h|v cena...
cd "$(dirname "$0")/bruto/$1"; f=$1; shift; [ $f = h ] && t=480 g=6x || t=230 g=10x
for s; do ( read a b < <(python3 -c "import json;e=json.load(open('$s.json'));print(e[0][0],e[-1][0])"); ffmpeg -v error -y -ss $a -to $b -i $s.mkv -vf "fps=2,scale=$t:-1:flags=area,tile=${g}2" -frames:v 1 c-$s.png ) & done; wait
magick $(printf 'c-%s.png ' "$@") -bordercolor red -border 2 -append ../folha-$f.png
