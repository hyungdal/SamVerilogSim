# HANDOFF (덮어쓰기, 60줄 이내)

갱신: 2026-12-24 (UTC), 세션 2 끝. 할 일 목록은 TASKS.md, 설계와 Icarus 실측 동작은 docs/DESIGN.md, 전체 계획은 docs/PLAN.md.

## 새 세션 시작 순서
지금까지의 작업은 모두 **`main`**에 있다. 이전 작업 브랜치 `claude/m2-verilog2005`는 모두 합쳐져 쓰지 않는다. 클라우드 세션에서는 원격 브랜치 삭제가 403으로 거부되어 남아 있을 수 있다(GitHub에서 지우면 된다).
1. `main`의 최신 커밋에서 시작한다.
2. `command -v iverilog || apt-get install -y iverilog` (기준 버전 12.0)
3. `tools/fetch_ext.sh` (ivtest, sv-tests, uvm-core 등을 ext/에 받는다. ext/는 git에 없음)
4. `tools/score.sh` (빌드, vlg·sv·verify.sh 동시 채점, 직전 대비 새로 깨진 테스트 표시. 채점은 약 5초). 아래 점수가 나오면 이어서 작업한다.
5. 실패 하나를 볼 때: `N=20 tools/cmp_ivtest.sh 테스트이름` (Icarus 출력과의 diff). Icarus 소스는 `git -C ext/iverilog show v12_0:경로`.

src/는 줄이 매우 길다. 편집은 `tools/multiedit.py`가 안전하다. 긴 줄 중간에 `//` 주석을 넣으면 뒤 코드가 사라진다.
세션을 마칠 때는 `/ship` (.claude/skills/ship).

## 현재 상태
M0, M1 완료. M2(Verilog-2005 핵심) 진행 중.

| 채점 | 세션 1 | 지금 | Icarus 12 |
|---|---|---|---|
| ivtest vlg | 1550/1776 | **1680/1776** | 1731/1775 |
| ivtest sv | 안 돌림 | **722/918** | 808/918 |
| verify.sh | 테스트 없음 | **30/30** | |
| ivtest vvp, sv-tests | 안 돌림 | 안 돌림 | 491/1565, 609/1028 |

vlg 실패 96개: GOLD 52, NOPASS 35, DIFF 3, NOERR 3, COMPILE 3. 원인별 분류는 TASKS.md.

## 다음 할 일
1. **specify 경로 지연과 SDF**(약 25개, 가장 큰 묶음). parser는 `IK::SpecPath`, `IK::TimingCheck`까지 만든다. 채울 곳은 `src/stubs.cpp`의 `bindSpecify`(지금은 경고만), 지연 적용은 `src/net.cpp`의 `DelaySpec`·`CaNode`·`Resolver`. `-gspecify`가 없으면 무시하는 것이 Icarus 동작이다. `=>` 폭 불일치 오류(par_mismatch)도 여기서.
2. NBA `<= @(event)` 묶음(`src/bind_stmt.cpp`의 `SK::NbAssign`), 변수 지연과 게이트의 시각 0 지연(`delaySpec`, `gate`), 스위치 강도.
3. system task 묶음, `-g2005`의 `logic` 키워드, 원인 미확인 테스트.
4. M2가 끝나면 `--list sv`의 나머지(COMPILE 114, NOERR 35 등)를 분류하고 M3로 간다.

## 아직 stub인 기능 (src/stubs.cpp, 쓰면 컴파일 오류를 낸다)
class 전체, randomize, covergroup, clocking, concurrent assertion, randsequence, DPI, wait_order, `##` 지연, sampled value 함수.
경고만 내고 넘어가는 것: `-gspecify`의 경로 지연과 타이밍 체크, `$sampled`(현재 값을 돌려줌).

## 실패한 접근과 이유
- `connect()` 전에 컴파일한 함수를 그대로 쓰는 것: alias가 바뀐 신호를 가리킨다. connect 뒤에 다시 컴파일해야 한다.
- `extend`가 계산 노드의 `w`를 바꾸는 것: `{a**b}`가 넓은 결과를 낸다. `Ex::ownW`인 노드는 MaskEx로 감싼다.

## Icarus와 일부러 다르게 한 것
- event 배열은 허용한다(1364-2005 문법에 있음). Icarus는 미지원이라 거부하므로 event_array는 실패로 둔다.
- `$sscanf`에 빈 입력과 `%s`를 주면 -1을 돌려준다(1800-2017 21.3.4.3). Icarus는 0이라 scanf4가 실패한다.
- VCD 버전 줄에 Icarus라고 쓰지 않는다. dump_memword는 그 줄까지 비교해서 통과할 수 없다. vcd-dup은 경고 문구도 다르다.
- 비트 선택에 대한 procedural assign은 표준(10.6.1)이 금지하지만 Icarus처럼 받고 경고를 낸다.
- 위쪽 인스턴스의 parameter(`top.P`)로 만든 상수식은 받는다. 아래쪽 인스턴스 것만 거부한다(Icarus는 둘 다 거부).
- 겹쳐 쓴 단항 연산자(`!&a`, `--a`가 아닌 `- -a`)는 받는다. 표준 문법에는 없고 Icarus는 문법 오류로 본다. `~ |a`류만 거부한다.
- fork 자식은 소스 순서로 시작한다. `%p`, `%l`은 `-g2005`에서도 지원한다. `br916*`, `pr1830834`의 식 인자 제한은 따라 하지 않는다.
- 시각 0에서 `?:`의 상수 입력, `v*2`·`v>>1`을 1비트에 넣을 때, `r||r`의 첫 값이 Icarus와 다를 수 있다(구현에 따른 순서).
