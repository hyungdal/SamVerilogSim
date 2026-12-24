# SamVerilogSim 작업 규칙

- 빌드: `make -j` → `build/vsim`. 채점: `./verify.sh`(Icarus 비교), `tools/run_ivtest.py`, `tools/run_svtests.py`.
- 계획은 docs/PLAN.md, 진행 상태는 HANDOFF.md(누적하지 말고 덮어써서 60줄 이내), 할 일은 TASKS.md.
- `tests/`는 사용자 소유: 수정·삭제 금지. 추가 테스트는 `tests_agent/`에 만든다.
- 테스트와 채점기를 약화시키거나 삭제하지 않는다. 테스트 이름·기대 출력을 시뮬레이터에 하드코딩하지 않는다.
- 애매한 동작은 IEEE 1800-2017을 기준으로 판단하고, Icarus와 일부러 다르게 한 것은 HANDOFF.md에 이유를 남긴다.
- 지원하지 않는 기능은 조용히 무시하지 말고 오류나 경고를 낸다.
- 작업 단위마다 채점 후 commit, push.
- 긴 로그는 파일로 남기고 필요한 부분만 읽는다.
