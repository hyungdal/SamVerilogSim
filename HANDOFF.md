# HANDOFF (덮어쓰기, 60줄 이내)

갱신: 2026-12-24 (UTC), 세션 5. 할 일 목록은 TASKS.md, 설계와 Icarus 실측 동작은 docs/DESIGN.md, 전체 계획은 docs/PLAN.md.

## 새 세션 시작 순서
최신 작업은 **`claude/peaceful-brahmagupta-450zno`**에 있다. `git log origin/main..origin/claude/peaceful-brahmagupta-450zno`에 커밋이 남아 있으면 아직 `main`에 없는 것이니 이 브랜치를 합친 자리에서 시작한다.
1. `command -v iverilog || (apt-get update && apt-get install -y iverilog)` (기준 버전 12.0. `apt-get update`를 빼면 패키지를 못 찾는다), `tools/fetch_ext.sh` (ivtest, sv-tests, uvm-core를 ext/에 받는다. ext/는 git에 없음)
2. `tools/score.sh` (빌드, ivtest 세 목록·sv-tests·verify.sh 동시 채점, 새로 깨진 테스트 표시. 채점은 약 10초)
3. "다음 할 일"의 **맨 위 하나만** 한다(CLAUDE.md). 끝나면 이 파일을 갱신해 push하고 멈춘다.

실패를 볼 때: `tools/why.py [-n 줄수] [-s] [-k NOERR,COMPILE,NOPASS,GOLD] sv|vlg|vvp [이름 정규식]` (diff의 `-`가 vsim). src/는 줄이 매우 길어 편집은 `tools/multiedit.py`가 안전하다. 긴 줄 중간에 `//` 주석을 넣으면 뒤 코드가 사라진다.

## 현재 상태
M0~M2 완료(타이밍 체크 제외). M3 거의 끝. M4는 sequence event만 남았다. 작업 트리에 하다 만 코드는 없다.

| 채점 | 세션 4 | 지금 | Icarus 12 |
|---|---|---|---|
| ivtest vlg / sv | 1756/1776, 897/918 | **1756/1776, 897/918** | 1731/1775, 808/918 |
| ivtest vvp | 1295/1565 | **1292/1565** | 491/1565 |
| sv-tests | 866/1028 | **897/1028** | 609/1028 |
| verify.sh | 85/85 | **106/106** | |

vvp가 3개 준 것은 8.25.1 검사 때문이다(아래 "일부러 다르게 한 것"). vvp 목록은 Icarus 개발판(13 이후)용이라 문구와 새 확장이 다르다.

## 다음 할 일 (한 세션에 하나씩, 위에서부터)
1. **타이밍 체크와 notifier**: `$setup $hold $setuphold $recovery $removal $recrem $skew $width $period $nochange`(31장), 위반 메시지, notifier 토글, `&&&` 조건, `edge [01,..]`. 지금은 src/specify.cpp의 `IK::TimingCheck`에서 경고만 하고 무시한다. parser는 끝났다: `it->name`이 이름, `it->list`가 인수(빈 인수는 null, 에지·조건은 EK::EdgeE의 op, a[1], name). vvp에서 실패하는 약 112개가 이름상 여기에 든다(`why.py -n 5 vvp '^(setup|hold|width|period|rec|removal)'`). 크면 $setuphold·$recrem의 음수 한계와 지연 신호(`timing_*` 23개)를 다음 세션으로 나눈다.
2. **SDF 나머지**: TIMINGCHECK, INTERCONNECT, COND(vvp의 sdf_* 41개). src/specify.cpp의 SDF 읽기 부분. TIMINGCHECK는 1번이 먼저다.
3. **randomize 뼈대**: rand/randc, pre/post_randomize, rand_mode, constraint_mode, srandom·get/set_randstate, `std::randomize`. stub은 `bindRandomize`, `randMethod`, `lowerRandomize`(src/stubs.cpp). 난수는 `rtRandom() curRng() seedRng rngText rngFrom`이 이미 있고, `ClassObj::rs`, `ClassType::randInfo`는 자리만 있다.
4. **제약 풀이기**: AST(`ConsItem`)는 끝났고 `ClassType::cons`는 비어 있다. 18장 실패 약 70개 중 63개는 UVM을 쓰는 테스트라 이것만으로는 점수가 거의 오르지 않는다. UVM의 전제다.
5. **clocking과 `##` 지연**, 6. **SVA**(sampled 함수, sequence, property, sequence event 9.4.2.4), 7. **covergroup**, 8. **UVM 구동**(ext/uvm-core, sv-tests의 약 100개).

## 아직 stub인 기능 (src/stubs.cpp, 쓰면 컴파일 오류를 낸다)
randomize(std::randomize 포함), covergroup, clocking, concurrent assertion, DPI, wait_order, `##` 지연, sampled value 함수.
경고만 내는 것: 타이밍 체크, PATHPULSE$, pulsestyle/showcancelled, SDF의 INTERCONNECT 등, `$sampled`(현재 값), LXT/FST 덤프(VCD로 쓴다), 코드 커버리지 함수(SV_COV_NOCOV 반환).
작은 제한: randsequence의 인수는 input만, unpacked union 멤버로의 연속 대입은 오류, unpacked union은 VCD에 나오지 않는다.

## 실패한 접근과 이유
- `connect()` 전에 컴파일한 함수를 그대로 쓰면 alias가 바뀐 신호를 가리킨다. connect 뒤에 다시 컴파일해야 한다.
- `extend`가 계산 노드의 `w`를 바꾸면 `{a**b}`가 넓은 결과를 낸다. `Ex::ownW`인 노드는 MaskEx로 감싼다.
- real의 0.0과 -0.0 변화를 연속 대입에만 전파하면 `a = -a` 고리가 끝나지 않는다(real_feedback). 그래서 전파하지 않는다(real_net_signed_zero 실패).

## Icarus와 일부러 다르게 한 것
Verilog
- event 배열은 허용한다(1364-2005 문법, event_array). `$sscanf`의 빈 입력과 `%s`는 -1(21.3.4.3, scanf4). VCD에 Icarus라고 쓰지 않는다(dump_memword, vcd-dup, br_gh156).
- `a <= @(ev) b`는 이벤트 뒤 NBA 영역에서 대입한다(4.9.4: nb_ec_*, pv_wr_vec*_nb_ec). 실수에 `%`는 거부한다(표 11-1).
- 범위를 벗어난 넓은 인덱스는 x를 읽는다(signed_a). rnmos 등은 강도를 줄인다(28.13).
- 경로 지연: 조건이 x면 참(30.4.4.1), 짧은 펄스는 없앤다(30.7), 병렬 경로는 비트마다 따로 계산한다(delayed_sfunc).
- 같은 이벤트를 기다리는 스레드는 기다린 순서대로 깨운다(pic). pr1403406b, resetall의 gold는 iverilog 명령행 경고를 포함한다.
- `%u`는 문자열 상수도 32비트 단위로 쓴다(string_const_vec_val). 같은 변수에 이은 두 포트는 서로 다른 net이라 하나를 force해도 다른 쪽은 그대로다(vlog95_port_alias_instance_nested).
- 비트 선택의 procedural assign은 Icarus처럼 받고 경고한다(10.6.1). 위쪽 인스턴스의 parameter로 만든 상수식과 `!&a`는 받는다. `~ |a`류와 이항 `~&`(-gicarus-misc)는 거부한다.
- `%p`, `%l`은 `-g2005`에서도 지원한다. br916*, pr1830834의 식 인자 제한은 따라 하지 않는다. 시각 0의 상수 입력 순서는 다를 수 있다.
SystemVerilog
- `min/max`의 `with`는 그 식 값의 최소·최대(7.12.1. Icarus는 필터로 본다), `sum() with (x > 3)`은 1비트 합(7.12.3), `find`는 `with`가 필요하다(7.12.1).
- 빈 배열의 `%p`는 `'{}`. class 메서드의 `%m`은 `모듈.클래스::메서드`. 형 없는 parameter의 폭은 식의 자기 결정 폭(6.20.2, param-width).
- 부호 없는 문맥 안의 `>>>`는 0으로 채운다(11.8.2, array_query_invalid_signedness). 자동 변수는 deferred assert의 인자로 값이 전달된다(16.4, sv_deferred_*).
- 함수 안의 fork-join_none, 배열 인자 동등(7.5.1), 6.24.1의 캐스트 등 표준이 허용하는 것은 Icarus가 거부해도 받는다: sv 목록의 always_latch_no_sens, br_gh840*, program3b, vvp 목록의 automatic_static_block_*, sv_vif_*_fail, sv_class_cast_*, sv_ref_arg_fail8~10 등.
- virtual interface를 `@(vif.x)`로 기다리는 중에 핸들이 바뀌면 다시 계산한다(9.4.2, sv_vif_event). 이름은 선언 뒤에만 보이고(6.21), 파일별 컴파일 단위는 `-u`로 나눈다.
- 매개변수가 있는 클래스를 `C::x`처럼 이름만으로 밖에서 쓰면 거부한다. `C#()::x`로 써야 한다(8.25.1, sv_class_param_scope_res, _static_call, _static_inherit). 정의되지 않은 forward typedef도 거부한다(6.18).
- `type(a) == type(b)`는 동등이 아니라 일치로 본다(6.23, 6.22.1). `$ungetc`는 성공하면 0이다(21.3.4.1).
- Verilog-AMS(약 15개), `$vpi_tree`, 새 버전 문구(eofmt_percent, br_gh1242 등)는 지원하지 않는다.
