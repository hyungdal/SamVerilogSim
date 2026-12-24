#!/usr/bin/env bash
# ivtest 실패의 첫 오류나 gold와의 diff를 한 번에 본다: [N=6] tools/why.sh sv|vlg [이름...]  (이름이 없으면 class를 뺀 실패 전부)
R=$(cd "$(dirname "$0")/.." && pwd); L=$1; shift; cd "$R/ext/iverilog/ivtest" || exit 1; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
for n in ${*:-$(grep -vw pass "$R/build/ivtest-$L.txt" | awk '{print $1}')}; do
  l=$(grep -E "^$n[[:space:]]" regress-$L.list | head -1); a=$(awk '{print $2}' <<<"$l" | cut -s -d, -f2- | tr , '\n' | grep -v '^-p' | tr '\n' ' ')
  o=$(timeout 10 "$R/build/vsim" -D__ICARUS__ -g2009 $a ./ivltests/$n.v 2>&1 | head -c 100000); [[ -z $NOCLASS && $o == *"class is not supported"* ]] && continue
  echo "== $n $(grep -E "^$n " "$R/build/ivtest-$L.txt" | cut -d' ' -f2-)"; g=$(sed -n 's/.*gold=\([^ ]*\).*/\1/p' <<<"$l")
  if [[ -n $g ]]; then diff <(echo "$o") gold/$g | head -${N:-6}; else tail -${N:-6} <<<"$o"; fi | cut -c1-200
done
