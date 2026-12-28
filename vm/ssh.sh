#!/bin/bash
# ssh para a VM de teste numero $W31VM (padrao 0)
D="$(cd "$(dirname "$0")" && pwd)"; o=(); while [ "$1" = -o ]; do o+=(-o "$2"); shift 2; done
exec ssh -q -i "$D/key" -p $((2231 + ${W31VM:-0})) -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile="$D/known_hosts${W31VM:-0}" "${o[@]}" dev@127.0.0.1 "$@"
