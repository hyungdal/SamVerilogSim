# SamVerilogSim 작업 규칙

- 빌드: `make -j` → `build/vsim`. 채점: `./verify.sh`(Icarus 비교), `tools/run_ivtest.py`, `tools/run_svtests.py`.
- 계획은 docs/PLAN.md, 진행 상태는 HANDOFF.md(누적하지 말고 덮어써서 60줄 이내), 할 일은 TASKS.md.
- `tests/`는 사용자 소유: 수정·삭제 금지. 추가 테스트는 `tests_agent/`에 만든다.
- 테스트와 채점기를 약화시키거나 삭제하지 않는다. 테스트 이름·기대 출력을 시뮬레이터에 하드코딩하지 않는다.
- 애매한 동작은 IEEE 1800-2017을 기준으로 판단하고, Icarus와 일부러 다르게 한 것은 HANDOFF.md에 이유를 남긴다.
- 지원하지 않는 기능은 조용히 무시하지 말고 오류나 경고를 낸다.
- 작업 단위마다 채점 후 commit, push.
- 한 세션에서는 HANDOFF.md "다음 할 일"의 맨 위 하나만 한다. 끝나면 다음 항목을 시작하지 말고, HANDOFF.md와 TASKS.md를 갱신해 push한 뒤 멈춘다. 다음 항목은 다음 세션이 이어서 한다. 이때 컨텍스트 사용량은 따지지 않는다.
- 맨 위 항목이 한 세션에 끝내기에 크면 먼저 작게 나눠 HANDOFF.md에 적고, 그중 첫 번째만 한다. 다 끝내지 못했으면 어디까지 했고 무엇이 남았는지 그 항목에 적는다.
- 긴 로그는 파일로 남기고 필요한 부분만 읽는다.
