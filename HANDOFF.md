# HANDOFF (덮어쓰기, 60줄 이내)

갱신: 2026-12-24 (UTC), 세션 3. 할 일 목록은 TASKS.md, 설계와 Icarus 실측 동작은 docs/DESIGN.md, 전체 계획은 docs/PLAN.md.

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
M0, M1, M2 완료(M2에서 남은 것은 타이밍 체크). M3(SV 설계 기능) 시작.

| 채점 | 세션 2 | 지금 | Icarus 12 |
|---|---|---|---|
| ivtest vlg | 1680/1776 | **1758/1776** | 1731/1775 |
| ivtest sv | 722/918 | **723/918** | 808/918 |
| verify.sh | 30/30 | **43/43** | |
| ivtest vvp, sv-tests | 안 돌림 | 안 돌림 | 491/1565, 609/1028 |

채점기는 이제 ivtest에 `-D__ICARUS__`를 준다. iverilog가 스스로 정의하는 매크로라서 검사가 더 많아진다(`build/vsim` 자체는 정의하지 않는다). vlg 실패 18개 중 17개는 아래의 "일부러 다르게 한 것"이고, pr1520314는 타이밍 체크다.

## 다음 할 일
1. `--list sv`의 실패(COMPILE 116, NOERR 35, GOLD 23, NOPASS 21)를 원인별로 묶어 M3를 진행한다.
2. sv-tests와 ivtest vvp 목록을 돌려 분류한다.
3. 타이밍 체크와 notifier(vvp 목록의 331개가 쓴다). parser는 `IK::TimingCheck`까지 만들고 `src/specify.cpp`가 경고만 낸다.

## 아직 stub인 기능 (src/stubs.cpp, 쓰면 컴파일 오류를 낸다)
class 전체, randomize, covergroup, clocking, concurrent assertion, randsequence, DPI, wait_order, `##` 지연, sampled value 함수.
경고만 내고 넘어가는 것: 타이밍 체크, PATHPULSE$, pulsestyle/showcancelled, SDF의 INTERCONNECT 등, `$sampled`(현재 값을 돌려줌).

## 실패한 접근과 이유
- `connect()` 전에 컴파일한 함수를 그대로 쓰는 것: alias가 바뀐 신호를 가리킨다. connect 뒤에 다시 컴파일해야 한다.
- `extend`가 계산 노드의 `w`를 바꾸는 것: `{a**b}`가 넓은 결과를 낸다. `Ex::ownW`인 노드는 MaskEx로 감싼다.

## Icarus와 일부러 다르게 한 것
- event 배열은 허용한다(1364-2005 문법에 있음). Icarus는 미지원이라 거부하므로 event_array는 실패로 둔다.
- `$sscanf`에 빈 입력과 `%s`를 주면 -1을 돌려준다(1800-2017 21.3.4.3). Icarus는 0이라 scanf4가 실패한다.
- VCD 버전 줄에 Icarus라고 쓰지 않는다. dump_memword, vcd-dup, br_gh156은 그 줄까지 비교해서 통과할 수 없다.
- `a <= @(ev) b`는 이벤트 뒤 NBA 영역에서 대입한다(4.9.4). Icarus는 이벤트를 낸 스레드 안에서 바로 대입해서 nb_ec_concat, nb_ec_multi_ev, pv_wr_vec4(a)_nb_ec가 실패한다.
- 실수에 `%`는 거부한다(표 11-1). Icarus는 받는다(mixed_type_div_mod, cfunc_assign_op_mixed/real).
- 범위를 벗어난 넓은 인덱스의 상위 비트를 버리지 않고 x를 읽는다(signed_a). rnmos 등은 강도를 줄인다(28.13).
- 경로 지연: 조건이 x면 참으로 보고(30.4.4.1), 지연보다 짧은 펄스는 없앤다(30.7).
- 같은 이벤트를 기다리는 스레드는 기다린 순서대로 깨운다. Icarus는 역순이라 pic의 출력 순서가 다르다. pr1403406b, resetall의 gold는 iverilog의 명령행 경고를 포함한다.
- 비트 선택에 대한 procedural assign은 표준(10.6.1)이 금지하지만 Icarus처럼 받고 경고를 낸다.
- 위쪽 인스턴스의 parameter(`top.P`)로 만든 상수식은 받는다. 아래쪽 인스턴스 것만 거부한다(Icarus는 둘 다 거부).
- 겹쳐 쓴 단항 연산자(`!&a`, `--a`가 아닌 `- -a`)는 받는다. 표준 문법에는 없고 Icarus는 문법 오류로 본다. `~ |a`류만 거부한다.
- fork 자식은 소스 순서로 시작한다. `%p`, `%l`은 `-g2005`에서도 지원한다. `br916*`, `pr1830834`의 식 인자 제한은 따라 하지 않는다.
- 시각 0에서 `?:`의 상수 입력, `v*2`·`v>>1`을 1비트에 넣을 때, `r||r`의 첫 값이 Icarus와 다를 수 있다(구현에 따른 순서).
