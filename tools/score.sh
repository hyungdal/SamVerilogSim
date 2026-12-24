#!/usr/bin/env bash
# 빌드한 뒤 ivtest(vlg, sv, vvp), sv-tests, verify.sh를 동시에 채점하고 새로 깨진 테스트를 보여 준다(4코어에서 약 35초).
# 결과: build/ivtest-*.txt, build/svtests.txt. 로그: build/score/
cd "$(dirname "$0")/.." || exit 1
L=build/score; mkdir -p "$L"
make -s -j"$(nproc)" >"$L/make.log" 2>&1 || { grep error "$L/make.log" | head; echo "빌드 실패"; exit 1; }
for l in vlg sv vvp; do python3 tools/run_ivtest.py --list $l -j2 >"$L/$l.log" 2>&1 & done
python3 tools/run_svtests.py >"$L/svtests.log" 2>&1 &
./verify.sh >"$L/verify.log" 2>&1 &
wait
for l in vlg sv vvp; do grep "^ivtest/" "$L/$l.log"; done
tail -n 1 "$L/svtests.log"; cat "$L/verify.log"
grep -h "^새로" "$L"/{vlg,sv,vvp,svtests}.log
true
