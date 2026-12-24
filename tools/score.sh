#!/usr/bin/env bash
# 빌드한 뒤 ivtest vlg·sv와 verify.sh를 동시에 채점하고, 직전 결과와 비교해 새로 깨진 테스트를 보여 준다.
cd "$(dirname "$0")/.." || exit 1
L=build/score; mkdir -p "$L"
make -s -j"$(nproc)" >"$L/make.log" 2>&1 || { grep error "$L/make.log" | head; echo "빌드 실패"; exit 1; }
for l in vlg sv; do if [[ -f build/ivtest-$l.txt ]]; then cp "build/ivtest-$l.txt" "$L/prev-$l.txt"; else : >"$L/prev-$l.txt"; fi; done
python3 tools/run_ivtest.py --list vlg -j2 >"$L/vlg.log" 2>&1 &
python3 tools/run_ivtest.py --list sv -j2 >"$L/sv.log" 2>&1 &
./verify.sh >"$L/verify.log" 2>&1 &
wait
for l in vlg sv; do tail -n 2 "$L/$l.log" | head -n 1; done
grep -v '^PASS' "$L/verify.log"; tail -n 1 "$L/verify.log"
for l in vlg sv; do [[ -s $L/prev-$l.txt ]] && diff <(sort "$L/prev-$l.txt") <(sort "build/ivtest-$l.txt") | grep '^>' | grep -v ' pass '; done
true
