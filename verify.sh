#!/usr/bin/env bash
# tests/ 와 tests_agent/ 의 테스트를 채점한다.
#  - 같은 이름의 .exp 가 있으면 그 기대 출력과 비교(Icarus가 지원하지 않는 기능용)
#  - 없으면 Icarus Verilog 출력과 비교. 첫 줄이 "// args:"로 시작하면 그 옵션을 양쪽에 준다(없으면 Icarus는 -g2012)
#  - tests_agent/reject/*.v 는 컴파일 오류로 거부해야 한다. 첫 줄의 "// args:" 뒤는 옵션
# SIM_CMD: 소스 파일을 인자로 받아 출력을 stdout에 내는 명령
cd "$(dirname "$0")" || exit 1
SIM_CMD=${SIM_CMD:-./build/vsim}

command -v iverilog >/dev/null || { echo "iverilog가 필요합니다"; exit 2; }
if [[ -f Makefile && $SIM_CMD == ./build/vsim ]]; then make -s -j"$(nproc)" >&2 || exit 1; fi
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
norm() { grep -v -e '\$finish called' -e '\$stop called'; }
pass=0 total=0
shopt -s nullglob
for t in tests/*.v tests/*.sv tests_agent/*.v tests_agent/*.sv; do
  total=$((total + 1)); args=$(sed -n '1s|^// args:||p' "$t")
  if [[ -e ${t%.*}.exp ]]; then
    norm <"${t%.*}.exp" >"$tmp/exp"
  else
    iverilog ${args:--g2012} -o "$tmp/ref.vvp" "$t" >/dev/null 2>&1 || { echo "BAD TEST $t"; continue; }
    timeout 30 vvp -n "$tmp/ref.vvp" 2>/dev/null | norm >"$tmp/exp"
  fi
  if timeout 30 $SIM_CMD $args "$t" >"$tmp/raw" 2>/dev/null &&
     diff -q "$tmp/exp" <(norm <"$tmp/raw") >/dev/null; then
    pass=$((pass + 1))
  else
    echo "FAIL $t"
  fi
done
for t in tests_agent/reject/*.v; do
  total=$((total + 1)); args=$(sed -n '1s|^// args:||p' "$t")
  timeout 30 $SIM_CMD $args "$t" >"$tmp/raw" 2>&1; rc=$?
  if [[ $rc -gt 0 && $rc -lt 124 ]] && grep -q 'error:' "$tmp/raw"; then pass=$((pass + 1)); else echo "FAIL $t"; fi
done
echo "PASS $pass/$total"
[[ $total -gt 0 && $pass -eq $total ]]
