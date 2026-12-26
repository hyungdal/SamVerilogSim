#!/usr/bin/env bash
# 제약 퍼저(tools/fuzz_cons.py)의 모든 모드를 한 번에 돌린다. 줄마다 "옵션 :: 시뮬레이터 출력의 마지막 줄 warn=경고 수"를 찍는다.
# 모든 줄이 fails=0, warn=0이어야 한다(randomize() failed 경고는 세지 않는다). 하나씩 차례로 돌려 10분쯤 걸린다(코어 하나만 쓴다).
# 사용: tools/fuzz_all.sh [시뮬레이터]   (기본 build/vsim. 검증용 빌드를 주면 그것으로 돌린다)
cd "$(dirname "$0")/.." || exit 1
sim=${1:-build/vsim}; tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
run() {
  local r='생성 실패(fuzz_cons.py가 시험 파일을 만들지 못했다)'  # 지난 실행의 결과가 남아 통과로 보이지 않게 한다.
  tools/fuzz_cons.py "$@" > "$tmp/f.sv" && r=$("$sim" "$tmp/f.sv" 2>&1)
  echo "$* :: $(echo "$r" | tail -1) warn=$(echo "$r" | grep -v 'randomize() failed' | grep -c -i 'warning')"
}
for s in 1 2 3 4 5 6 7 8; do
  run --seed $s --n 300 --depth $((2 + s % 4)); run --x --seed $s --n 300 --depth $((2 + s % 4)); run --fn --seed $s --n 300 --depth $((2 + s % 4))
done
for s in $(seq 1 24); do run --arr --seed $s --n 200 --depth $((1 + s % 4)); done
for s in $(seq 1 12); do run --soft --seed $s --n 200 --depth $((1 + s % 4)); done
for s in $(seq 1 8); do run --uq --seed $s --n 100; done
for s in $(seq 1 8); do run --pair --seed $s --n 100; done
for s in $(seq 1 8); do run --pair --sb --seed $s --n 100; done
for s in $(seq 1 8); do run --pair --aff --seed $s --n 100; done
for s in $(seq 1 8); do run --pair --prod --seed $s --n 100; done
for s in $(seq 1 8); do run --pair --sub --seed $s --n 100; done
