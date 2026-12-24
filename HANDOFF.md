# HANDOFF (덮어쓰기, 60줄 이내)

갱신: 2026-12-24 (UTC), 세션 1 끝. 할 일 목록은 TASKS.md, 설계와 Icarus 실측 동작은 docs/DESIGN.md, 전체 계획은 docs/PLAN.md.

## 새 세션 시작 순서
1. `command -v iverilog || apt-get install -y iverilog` (기준 버전 12.0)
2. `tools/fetch_ext.sh` (ivtest, sv-tests, uvm-core 등을 ext/에 받는다. ext/는 git에 없음)
3. `make -j8` 후 `python3 tools/run_ivtest.py --list vlg` (약 35초). 1550/1776이 나오면 이어서 작업해도 된다.
4. 실패 하나를 볼 때: `N=20 tools/cmp_ivtest.sh 테스트이름` (Icarus 출력과의 diff)

## 현재 상태
- M0(계획·채점기), M1(전처리기·lexer·parser) 완료. M2(Verilog-2005 핵심) 진행 중이고 시뮬레이션이 실제로 돈다.
- 점수

| 채점 | vsim | Icarus 12 |
|---|---|---|
| ivtest vlg | **1550/1776** | 1731/1775 |
| ivtest sv | 아직 안 돌림 | 808/918 |
| ivtest vvp | 아직 안 돌림 | 491/1565 |
| sv-tests | 아직 안 돌림 | 609/1028 |

- vlg 실패 226개: GOLD 65, NOPASS 64, NOERR 63, COMPILE 27, TIMEOUT 4, DIFF 2, CRASH 1. 원인별 분류는 TASKS.md의 M2.
- `./verify.sh`는 tests/와 tests_agent/에 테스트가 아직 없어 채점할 것이 없다.
- 마지막 채점 뒤로 src/는 바뀌지 않았다.

## 다음 할 일
1. **시각 0 순서**(하던 일, 코드는 아직 안 고침): 규칙은 docs/DESIGN.md의 "시각 0". 고칠 곳은 `src/sim.cpp`의 runSim, `src/net.cpp`의 CaNode, `src/sched.cpp`의 알림 함수.
2. 기본 timescale을 1ns에서 1s로 (`timescale 없는 모듈`). parser의 기본 unitExp/precExp도 함께.
3. TASKS.md의 M2 나머지. specify·SDF 지연이 약 25개로 가장 큰 덩어리이고, 그다음이 거부 검사(NOERR) 63개다.
4. M2가 끝나면 `--list sv`를 처음 채점하고 M3로 간다.

## 아직 stub인 기능 (src/stubs.cpp, 쓰면 컴파일 오류를 낸다)
class 전체, randomize, covergroup, clocking, concurrent assertion, randsequence, DPI, wait_order, `##` 지연, sampled value 함수.
예외로 조용히 넘어가는 것: specify 블록(`bindSpecify`가 빈 함수), `$sampled`(현재 값을 그대로 돌려줌). 구현할 때까지 경고를 붙여야 CLAUDE.md 규칙에 맞는다.

## 실패한 접근과 이유
- 모든 연속 대입을 스레드보다 먼저 평가하고 이벤트 없이 끝내는 방식(현재 코드): `always @(상수 net)`이 시각 0에 깨어나지 않아 Icarus와 다르다.
- `Signal::net`을 `vector<NetLeaf*>*`로 두는 것: finishNets와 형이 맞지 않아 `vector<NetLeaf>*`로 바꿨다.
- `connect()` 전에 컴파일한 함수를 그대로 쓰는 것: alias가 바뀐 신호를 가리킨다. 상수식용으로 먼저 컴파일한 함수는 connect 뒤에 다시 컴파일해야 한다.

## Icarus와 일부러 다르게 한 것
- fork 자식은 소스 순서로 시작한다(Icarus 12는 역순으로 출력). 표준은 순서를 정하지 않는다.
- `%p`, `%l`은 `-g2005`에서도 지원한다(Icarus는 경고만 낸다).
- `br916*`, `pr1830834`의 `$strobe/$monitor` 식 인자 제한은 Icarus 자체의 한계라 따라 하지 않는다. 이 테스트들은 실패로 둔다.
