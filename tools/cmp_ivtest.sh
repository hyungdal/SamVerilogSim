#!/bin/bash
# ivtest 테스트를 vsim과 Icarus로 돌려 출력 차이를 보여준다. 사용: tools/cmp_ivtest.sh 이름... (N=줄수)
R=$(cd "$(dirname "$0")/.." && pwd); I=$R/ext/iverilog/ivtest; N=${N:-8}
one() {
  n=$1; W=$(mktemp -d); cd "$W"; for d in ivltests gold contrib; do ln -s "$I/$d" $d; done; mkdir work log
  l=$(grep -hE "^$n[[:space:]]" "$I"/regress-{vlg,sv,vvp}.list | head -1); set -- $l; dir=$3; a=$(echo "$2" | cut -s -d, -f2- | tr , ' ')
  f=$dir/$n.v; g=; grep -qE "^$n[[:space:]]" "$I/regress-sv.list" && g=-g2009
  if [[ "$2" == *.json ]]; then f=ivltests/$(python3 -c "import json,sys;print(json.load(open(sys.argv[1]))['source'])" "$I/$2"); a=$(python3 -c "import json,sys;print(' '.join(json.load(open(sys.argv[1])).get('iverilog-args',[])))" "$I/$2"); fi
  { timeout 10 iverilog $g $a -o x.vvp $f && timeout 10 vvp -n x.vvp; } > ref 2>&1; ulimit -v 3000000; timeout 10 "$R/build/vsim" -D__ICARUS__ $g $a $f > out 2>&1; rc=$?
  echo "=== $n rc=$rc"; diff -a ref out | head -"$N" | cut -c1-200; cd /; rm -rf "$W"
}
for t in "$@"; do one "$t"; done
