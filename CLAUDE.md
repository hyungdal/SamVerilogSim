# SamVerilogSim 작업 규칙

- 빌드: `make -j` → `build/vsim`. 채점: `./verify.sh`(Icarus 비교), `tools/run_ivtest.py`, `tools/run_svtests.py`.
- 계획은 docs/PLAN.md, 진행 상태는 HANDOFF.md(누적하지 말고 덮어써서 60줄 이내), 할 일은 TASKS.md.
- `tests/`는 사용자 소유: 수정·삭제 금지. 추가 테스트는 `tests_agent/`에 만든다.
- 새 기능을 구현하면 그 기능의 테스트 파일을 `tests_agent/`에 5개 이상 넣는다. 파일마다 서로 다른 경우를 본다(기본 동작, 경계값, 다른 기능과의 조합, 호출 사이에 상태가 바뀌는 경우, 오류·거부 등). 한 파일에 몰아넣지 않는다. 기대 출력은 난수열에 기대지 않게 쓴다.
- 테스트와 채점기를 약화시키거나 삭제하지 않는다. 테스트 이름·기대 출력을 시뮬레이터에 하드코딩하지 않는다.
- 애매한 동작은 IEEE 1800-2017을 기준으로 판단하고, Icarus와 일부러 다르게 한 것은 HANDOFF.md에 이유를 남긴다.
- 지원하지 않는 기능은 조용히 무시하지 말고 오류나 경고를 낸다.
- 작업 단위마다 채점 후 commit, push.
- 한 세션에서는 HANDOFF.md "다음 할 일"의 맨 위 하나만 한다. 끝나면 다음 항목을 시작하지 말고, HANDOFF.md와 TASKS.md를 갱신해 push한 뒤 멈춘다. 다음 항목은 다음 세션이 이어서 한다. 이때 컨텍스트 사용량은 따지지 않는다.
- 맨 위 항목이 한 세션에 끝내기에 크면 먼저 작게 나눠 HANDOFF.md에 적고, 그중 첫 번째만 한다. 다 끝내지 못했으면 어디까지 했고 무엇이 남았는지 그 항목에 적는다.
- 기능 구현 세션을 다섯 번 마치면 그다음 세션은 "다음 할 일"을 하지 않고 simplify 스킬로 지난 코드 정리 뒤에 바뀐 코드를 정리한다. 동작과 점수는 그대로 두고, 테스트·기대 출력·채점기는 고치지 않는다(테스트 5개 규칙은 해당 없음). 커밋 제목은 `코드 정리:`로 시작한다. 남은 횟수는 HANDOFF.md "새 세션 시작 순서"의 `simplify까지 남은 기능 구현 세션`에 적는다. 기능 구현 세션(버그 수정·속도 개선 포함)을 마칠 때 하나 줄이고, 0이면 그 세션은 코드 정리를 한 뒤 5로 되돌린다.
- 긴 로그는 파일로 남기고 필요한 부분만 읽는다.

## 파일과 디렉터리

디렉터리마다 CLAUDE.md에 파일별 역할을 적어 둔다. 파일을 더하거나 지우거나 역할을 바꾸면 그 디렉터리의 CLAUDE.md도 함께 고친다.

- `CLAUDE.md`: 작업 규칙(위)과 이 목록.
- `HANDOFF.md`: 다음 세션에 넘기는 진행 상태. 시작 순서, 점수, 다음 할 일, 실패한 접근, Icarus와 다르게 한 것.
- `TASKS.md`: 할 일 목록과 끝낸 일의 표시.
- `Makefile`: `src/*.cpp`를 빌드해 `build/vsim`을 만든다.
- `verify.sh`: `tests/`와 `tests_agent/`의 테스트를 채점한다(`.exp`나 Icarus 출력과 비교, `reject/`는 오류 여부).
- `.gitignore`: `build/`, `ext`, 파형 파일 등 저장소에 넣지 않는 것.
- `tmp.txt`: 어디에서도 쓰지 않는 1바이트 파일. 커밋 6d084ef에 함께 들어갔다.
- `src/`: 시뮬레이터 소스. → `src/CLAUDE.md`
- `tools/`: 채점과 개발용 스크립트. → `tools/CLAUDE.md`
- `docs/`: 계획과 설계 메모. → `docs/CLAUDE.md`
- `tests_agent/`: 에이전트가 더한 테스트. → `tests_agent/CLAUDE.md`, `tests_agent/reject/CLAUDE.md`
- `tests/`: 사용자 소유 테스트를 두는 자리. 지금 저장소에는 없다.
- `.claude/skills/start/SKILL.md`: `/start`. 인계를 받아 할 일 하나를 하고 멈추는 절차.
- `.claude/skills/ship/SKILL.md`: `/ship`. 컨텍스트가 찼을 때 인계하고 commit, push, 오래된 브랜치 정리까지 하는 절차.
- `.claude/skills/ship/scripts/context_usage.py`: 현재 세션의 컨텍스트 사용량을 대화 기록에서 읽는다.
- `.claude/skills/ship/scripts/old_branches.sh`: 지워도 되는 브랜치와 확인이 필요한 브랜치를 나눠 보여 준다(지우지는 않는다).
- `build/`: 빌드 결과와 채점 결과(git 무시). `ext/`: `tools/fetch_ext.sh`가 받는 외부 테스트(git 무시).
