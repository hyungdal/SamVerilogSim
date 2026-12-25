# HANDOFF (덮어쓰기, 60줄 이내)
갱신: 2026-12-25 (UTC), 세션 16(코드 정리). 할 일 목록은 TASKS.md, 설계와 Icarus 실측 동작은 docs/DESIGN.md, 전체 계획은 docs/PLAN.md.

## 새 세션 시작 순서
새 세션은 **`claude/focused-knuth-wecpci`** 브랜치에서 시작하고 여기에만 push한다(최신 작업은 세션 15의 제약 풀이기 1d-2와 세션 16의 코드 정리까지). `main`에는 지휘 세션이 작업 세션이 끝날 때마다 fast-forward로 합치므로, 시작할 때 두 브랜치는 같은 커밋이다. `main`에 직접 push하거나 PR을 만들지 않는다.
1. `command -v iverilog || (apt-get update && apt-get install -y iverilog)` (기준 버전 12.0. `apt-get update`를 빼면 패키지를 못 찾는다), `tools/fetch_ext.sh` (ivtest, sv-tests, uvm-core를 ext/에 받는다. ext/는 git에 없음)
2. `tools/score.sh` (빌드, ivtest 세 목록·sv-tests·verify.sh 동시 채점, 새로 깨진 테스트 표시. 채점은 약 10초). 제약 풀이기를 고쳤으면 `for s in 1 2 3 4 5 6 7 8; do tools/fuzz_cons.py --seed $s --n 300 --depth $((2 + s % 4)) > /tmp/f.sv && build/vsim /tmp/f.sv | tail -1; done`도 돌린다(모두 `fails=0`이어야 한다. 세션 15는 시드 1~40까지 봤다. `--x`는 상태 변수에 x를 넣는다. 난수 지수의 `**`도 이 모드의 `power`가 만든다). 배열 제약은 `--arr`을 붙여 같은 식으로 돌린다(`--n 200 --depth $((1 + s % 4))`, 시드 1~80에서 `fails=0`이고 `not supported` 경고가 없어야 한다). soft, disable soft, dist, solve-before는 `--soft`로 본다(`--n 200 --depth $((1 + s % 4))`, 시드 1~40에서 `fails=0`. `randomize() failed` 경고는 해가 없는 클래스라 나오는 것이다). 함수 호출은 `--fn`으로 본다(`--n 300 --depth $((2 + s % 4))`, 시드 1~8과 `--n 200 --depth $((1 + s % 4))`의 9~40에서 `fails=0`이고 `randomize() failed` 말고는 경고가 없어야 한다. `ordered`는 인자를 먼저 정해서 실패한 수다). 타이밍 체크를 고쳤으면 `tools/run_tchk.py [--sdf]`도 돌린다(Icarus의 VPI 감시 테스트에 적힌 위반 시각과 비교. 채점 목록에는 없는 테스트다). 포트 연결이나 포트 버퍼를 고쳤으면 `exec build/vsim -gspecify -ginterconnect "$@"` 한 줄짜리 래퍼로 `tools/run_ivtest.py --sim 래퍼 .`(정규식을 주면 결과 파일을 덮어쓰지 않고 테스트별 결과를 찍는다)를 돌려 `-gspecify`만 붙인 래퍼의 결과와 같은지 본다(세션 10에서도 같았다)
3. "다음 할 일"의 **맨 위 하나만** 한다(CLAUDE.md). 끝나면 이 파일을 갱신해 push하고 멈춘다.
4. 실패를 볼 때: `tools/why.py [-n 줄수] [-s] [-k NOERR,COMPILE,NOPASS,GOLD] sv|vlg|vvp [이름 정규식]` (diff의 `-`가 vsim). src/는 줄이 매우 길어 편집은 `tools/multiedit.py`가 안전하다. 긴 줄 중간에 `//` 주석을 넣으면 뒤 코드가 사라진다.

## 현재 상태
M0~M2 완료(SDF 일부 제외). M3 거의 끝. M4는 sequence event만 남았다. M5는 제약 풀이기(src/cons.cpp, src/sat.cpp, 설계는 DESIGN.md "제약 풀이")의 1a, 1b, 1c와 1d-2까지 했다. 작업 트리에 하다 만 코드는 없다. 표의 점수는 인계할 때 다시 잰 값이다. 디렉터리마다 CLAUDE.md에 파일별 역할을 적어 두었다(파일을 더하거나 역할이 바뀌면 같이 고친다). 세션 15(제약 1d-2 난수 지수의 `**`, 표 11-4): `CS::ctx`의 `T::StarStar`가 지수의 비트마다 `결과 = 비트 ? 결과 * 밑 : 결과`, `밑 = 밑 * 밑`으로 편다(지수가 상태면 상수가 접혀 예전과 같은 회로다). 폭 W에서 `2^i >= W`이고 `i >= W-2`인 지수 비트는 곱하지 않고 "켜졌고 밑이 짝수면 0"으로 둔다. 부호 있는 지수가 음수면 `wv::pow`처럼 밑 0은 x, 1은 1, 부호 있는 -1은 ±1, 나머지는 0이다(음수 상태 지수의 경고도 없어졌다). 테스트는 tests_agent/cons_pow.sv, 퍼저는 `power`가 난수 지수를 만든다(0의 음수 제곱은 나눗수처럼 "x 없는 해"로 따로 센다). 회로를 일부러 망가뜨린 변이 7개 중 4개는 퍼저가, 나머지 3개(음수 지수의 ±1 값, 큰 지수의 경계)는 cons_pow.sv가 잡는다. 퍼저가 함께 찾은 기존 버그도 고쳤다: `x inside {빈 배열.sum()}`처럼 상태 값이 좁은 폭으로 돌아오면 `==?`가 아래 비트만 견줬다(tests_agent/cons_inside_sum.sv). 퍼저 네 모드와 `--x`의 212회, ASan/UBSan 빌드 모두 깨끗하다. 속도(실측): 밑이 상수인 `r == 2 ** e`(32비트)는 호출당 1ms, 밑과 지수가 다 난수인 32비트 `r == b ** e`는 약 0.2초, 64비트 밑에 6비트 지수는 약 0.6초다(곱셈기가 2·min(지수 폭, W-2)개쯤이라서다. 1d-4, 1d-5에서 함께 본다). 18장의 남은 실패 63개는 모두 UVM을 쓰는 테스트다. 세션 16은 기능을 더하지 않고 세션 13~15가 바꾼 코드(cons.cpp, cons.h, rand.cpp, fuzz_cons.py)만 정리했다: 겹친 코드를 도우미(`eachElem`, `overlaps`, `plLoc`, `differ`, `once`, `permInit`, 퍼저의 `LOOP`)로 모으고 쓰지 않는 것(`SolveVar::randc`, `CS::waitFrom`, 닿지 않는 검사)을 지웠다. 퍼저 다섯 모드 48회의 생성 파일과 실행 출력이 정리 전 바이너리와 바이트 단위로 같다. 읽다가 본 의심 세 가지는 고치지 않고 TASKS.md의 1d-6에 적었다.

| 채점 | 세션 15 | 지금 | Icarus 12 |
|---|---|---|---|
| ivtest vlg / sv | 1757/1776, 897/918 | **1757/1776, 897/918** | 1731/1775, 808/918 |
| ivtest vvp | 1420/1565 | **1420/1565** | 491/1565 |
| sv-tests | 912/1028 | **912/1028** | 609/1028 |
| verify.sh | 180/180 | **180/180** | |

vvp 목록은 Icarus 개발판(13 이후)용이라 문구와 새 확장이 다르다. `tools/run_tchk.py --sdf`는 237개 중 200개 통과, 21개는 비교할 시각이 없고, 16개는 원인을 확인했다: VPI로 한계를 바꿈 2(*_hdl_vpi_put), 도구가 세지 못하는 체크 4(period_hdl_objects, period/width_hdl_sdf_units, recrem_delayed_enable), 나머지 10은 아래 "타이밍 체크"의 차이.

## 다음 할 일 (한 세션에 하나씩, 위에서부터)
1. **제약 1d-3: 연관 배열의 난수 인덱스** (지금은 `an index of an associative array` 경고. cons.cpp의 `CS::places`가 `BO::Elem`에서 Unsup을 던진다. 있는 키마다 `인덱스 == 키`를 조건으로 자리를 내고, 없는 키는 x로 두면 다른 배열의 난수 인덱스와 같은 꼴이 된다. cons_unsup.sv의 c2를 해당 테스트로 옮기고 퍼저의 `--arr`에 연관 배열을 넣어 견준다). 제약 1d는 세션 14에서 여섯 조각으로 나눴고(TASKS.md) 이것이 셋째다. 그 뒤는 한 세션에 하나씩: **1d-4** 드문 해의 분포와 속도(값을 고를 때 최솟값·최댓값을 찾는 풀이 2W번이 시간을 다 쓴다. 후보의 윗부분만 가정하고 아래는 풀이기에 맡기는 방법을 생각했다), **1d-5** 펼친 논리식을 호출 사이에 다시 쓰기와 큰 배열의 속도(변수마다 SAT를 여러 번 부르고 한 번이 묶음 전체에 비례해 원소 수의 제곱으로 느려진다), **1d-6** 1c와 1d-1의 남은 구석(TASKS.md). 풀이기의 구조는 DESIGN.md "제약 풀이"에 있고, 항목마다 퍼저에 그 기능을 넣어 견준다. 18장의 남은 실패 63개는 모두 UVM을 쓰는 테스트라 sv-tests 점수는 오르지 않는다.
2. **clocking과 `##` 지연**, 3. **SVA**(sampled 함수, sequence, property, sequence event 9.4.2.4), 4. **covergroup**, 5. **UVM 구동**(ext/uvm-core, sv-tests의 약 100개. 지금 uvm_pkg.sv는 `reg/uvm_reg_model.svh:300`의 `negative value for unsigned enum 'UVM_CVR_ALL'`에서 먼저 멈춘다. 원인은 아직 보지 않았다).

## 아직 stub인 기능 (src/stubs.cpp, 쓰면 컴파일 오류를 낸다)
covergroup, clocking, concurrent assertion, DPI, wait_order, `##` 지연, sampled value 함수.
경고만 내는 것: 제약 중 아직 풀지 못하는 것(그 제약만 빼고 나머지는 지킨다: 연관 배열의 난수 인덱스, 난수 인덱스로 고른 배열의 size()·축약 메서드, 난수 조건 아래의 `disable soft`, 난수에 기대는 dist 가중치. `solve ... before`의 순환은 경고하고 그 순서를 무시한다), PATHPULSE$, pulsestyle/showcancelled, SDF의 NETDELAY, RETAIN, TIMINGENV, 펄스 한계와 `-ginterconnect` 없이 읽은 INTERCONNECT·PORT, `$sampled`(현재 값), LXT/FST 덤프(VCD로 쓴다), 코드 커버리지 함수(SV_COV_NOCOV 반환). 작은 제한: 제약이 배열을 늘려도 객체는 만들지 않고(18.4, 새 원소는 null), 크기와 원소를 함께 건 제약은 크기를 16가지까지만 바꿔 본다. randomize()의 인자는 속성 이름만 되고, randc는 64비트까지이며, 큐 원소의 rand_mode는 위치를 따른다. randsequence의 인수는 input만, unpacked union 멤버로의 연속 대입은 오류, unpacked union은 VCD에 나오지 않는다. 연관 배열의 좁은 부호 없는 인덱스가 부호 확장된다(`int h[int]`에 `bit [1:0]` 2를 쓰면 키가 -2. TASKS.md, 아직 고치지 않음). INTERCONNECT는 한 부하 비트에 출발 포트마다 다른 지연을 따로 두지 못하고(마지막 값, 경고), 버퍼가 없는 포트(inout, 이어지지 않은 포트, 식·상수·스트리밍 연결, 바깥에 다른 드라이버가 있는 output, 경로 지연의 목적지 output)가 부하면 `Could not find intermodpath!`라고 한다. VPI로 intermodpath를 보는 테스트는 채점 목록에 없다. `-ginterconnect`에서 output 포트에 이은 스트리밍 연결은 비트 순서가 틀린다(TASKS.md, 아직 고치지 않음).

## 실패한 접근과 이유
- `connect()` 전에 컴파일한 함수를 그대로 쓰면 alias가 바뀐 신호를 가리킨다. connect 뒤에 다시 컴파일해야 한다.
- `extend`가 계산 노드의 `w`를 바꾸면 `{a**b}`가 넓은 결과를 낸다. `Ex::ownW`인 노드는 MaskEx로 감싼다.
- real의 0.0과 -0.0 변화를 연속 대입에만 전파하면 `a = -a` 고리가 끝나지 않는다(real_feedback). 그래서 전파하지 않는다(real_net_signed_zero 실패).
- 제약의 크기 변수를 고른 뒤 값은 풀이기의 답(`Sat::val`)에서 읽으면 안 되는 경우가 있다: 단위 절로 정해져 혼자 남은 변수는 풀린 적이 없어 답이 0이다(1비트 변수의 실패 원인). `Sat::fixed`를 먼저 본다. 크기를 쓴 제약이 모두 미뤄지는 경우(`a[0] < a.size()`)에 크기를 굳히지 않으면 `solveAll`이 끝나지 않는다.
- 퍼저의 `--soft`는 `disable soft`를 무시하는 변이를 잘 못 잡는다(3600개 클래스 중 2개). 버려진 soft가 그보다 낮은 soft와 부딪혀야만 드러나기 때문이다. disable soft는 tests_agent/cons_soft.sv가 본다. 우선순위를 뒤집는 변이는 바로 잡는다. 함수 호출의 인자 변수를 한꺼번에 굳히면 `a[i] == f(a[i-1])` 같은 연쇄가 늘 실패한다(a[1]도 a[2]의 인자라 함께 굳는다). 미룬 제약의 "호출 밖 변수"는 뒤로 미뤄야 한다. 이때 바깥 호출의 인자(`m(sq(k) + x)`의 x)를 호출 밖 변수로 세면 없는 순환이 생긴다.
- 제약의 나눗셈을 `q*d + r == n`(새 변수 q, r)으로 두면 n과 d가 정해져도 전파로 몫이 나오지 않아 큰 상수 나눗수(`a % 32'hfffffff8`)에서 풀이기가 포기한다. 나눗셈 회로로 바꿨다. 둘을 같이 넣으면 절만 두 배가 되고 더 빠르지 않았다. 값을 고르는 풀이에 conflict 한도가 없으면 `u % v == 17`이 호출당 1초를 넘는다.

## Icarus와 일부러 다르게 한 것
Verilog
- event 배열은 허용한다(1364-2005 문법, event_array). `$sscanf`의 빈 입력과 `%s`는 -1(21.3.4.3, scanf4). VCD에 Icarus라고 쓰지 않는다(dump_memword, vcd-dup, br_gh156). `a <= @(ev) b`는 이벤트 뒤 NBA 영역에서 대입한다(4.9.4: nb_ec_*, pv_wr_vec*_nb_ec). 실수에 `%`는 거부한다(표 11-1).
- 범위를 벗어난 넓은 인덱스는 상수여도 x를 읽고 쓰기는 버린다(signed_a. Icarus 12는 64비트로 잘라 쓴다). rnmos 등은 강도를 줄인다(28.13).
- 경로 지연: 조건이 x면 참(30.4.4.1), 짧은 펄스는 없앤다(30.7), 병렬 경로는 비트마다 따로 계산한다(delayed_sfunc).
- 같은 이벤트를 기다리는 스레드는 기다린 순서대로 깨운다(pic). pr1403406b, resetall의 gold는 iverilog 명령행 경고를 포함한다. `%u`는 문자열 상수도 32비트 단위로 쓴다(string_const_vec_val). 같은 변수에 이은 두 포트는 서로 다른 net이라 하나를 force해도 다른 쪽은 그대로다(vlog95_port_alias_instance_nested).
- 비트 선택의 procedural assign은 Icarus처럼 받고 경고한다(10.6.1). 위쪽 인스턴스의 parameter로 만든 상수식과 `!&a`는 받는다. `~ |a`류와 이항 `~&`(-gicarus-misc)는 거부한다.
- `%p`, `%l`은 `-g2005`에서도 지원한다. br916*, pr1830834의 식 인자 제한은 따라 하지 않는다. 시각 0의 상수 입력 순서는 다를 수 있다.
- 타이밍 체크: 표준이 허용하는 벡터 단자(31.8), 비트·부분 선택 단자, `edge [..]` 단자, `&&& (EN == 1'b1)`은 받는다: *_hdl_vector*_fail, *_selected_fail, *_edge_data/reference_fail, width_hdl_edge_unsupported, setuphold_hdl_data_condition_fail, timing_delayed_bit_*reference_fail(vvp의 NOERR 23개). 조건이 x면 `!==`도 거짓이다(31.7, pulse_cond_four_state). Icarus는 참으로 본다. 풀 수 있는 음수 한계는 0으로 바꾸지 않는다. Icarus는 체크가 겹치면 0으로 바꿔 위반이 더 나거나 원래 시각에 보고한다(recrem_shared_signed_fallback, recrem_falling_standalone_release, setuphold_shared_reference_fallback, recrem_falling_control_width_fallback, recrem_falling_removal_sdf_fallback, recrem_startup_groups).
- SDF의 타이밍 체크: 음수 한계를 묶은 체크에 그대로 적용하고, 시각 0 뒤에 불러도 적용하며 가던 값을 새 도착 시각으로 옮긴다. Icarus는 0으로 바꾸거나 거부한다(문구: setuphold/recrem_sdf_info, *_diagnostics, recrem_falling_removal_sdf_late, _tick. 시각: *_hdl_sdf_map, recrem_shared_signed_writes, setuphold_cond_signed_window, *_startup_*_reject). SDF의 `!x`는 `~x`와 같게 본다.
- SDF의 COND: 같은 조건의 경로에 적용한다(32.4.1 [기억]). Icarus는 1비트 신호와 `1'b0`, `1'b1`의 비교만 지원해서, 글이 같아도 벡터 조건(`E`, `V == 1'b1`)은 못 찾고 `E && F`, `1'b1 == E`, `1'b1`은 `COND not supported.`라고 한다. 우리는 어떤 식이든 비교하고 없으면 `Unable to match`라고 한다. 모델의 `E == 1`은 SDF의 `E == 1'b1`과 같게 본다(SDF에서는 두 상수가 같다): sdf_cond_reject, _expr_reject, _or_reject.
- SDF의 INTERCONNECT: 출발 포트가 없거나 부하와 다른 net이면 경고하고 부하에 그대로 적용한다(32.4.4 [기억]). Icarus는 `Could not find intermodpath!`라며 건너뛴다(sdf_interconnect_declared_bit). `-ginterconnect`면 한 net에 이은 두 input 포트가 따로 갱신되므로 그 사이의 값이 보일 수 있다(tests_agent/sdf_cond.v에 강제로 붙이면 폭 0인 변화가 하나 더 나온다).
SystemVerilog
- `min/max`의 `with`는 그 식 값의 최소·최대(7.12.1. Icarus는 필터로 본다), `sum() with (x > 3)`은 1비트 합(7.12.3), `find`는 `with`가 필요하다(7.12.1).
- 빈 배열의 `%p`는 `'{}`. class 메서드의 `%m`은 `모듈.클래스::메서드`. 형 없는 parameter의 폭은 식의 자기 결정 폭(6.20.2, param-width). 부호 없는 문맥 안의 `>>>`는 0으로 채운다(11.8.2, array_query_invalid_signedness). 자동 변수는 deferred assert의 인자로 값이 전달된다(16.4, sv_deferred_*).
- 함수 안의 fork-join_none, 배열 인자 동등(7.5.1), 6.24.1의 캐스트 등 표준이 허용하는 것은 Icarus가 거부해도 받는다: sv 목록의 always_latch_no_sens, br_gh840*, program3b, vvp 목록의 automatic_static_block_*, sv_vif_*_fail, sv_class_cast_*, sv_ref_arg_fail8~10 등.
- virtual interface를 `@(vif.x)`로 기다리는 중에 핸들이 바뀌면 다시 계산한다(9.4.2, sv_vif_event). 이름은 선언 뒤에만 보이고(6.21), 파일별 컴파일 단위는 `-u`로 나눈다.
- 매개변수가 있는 클래스를 `C::x`처럼 이름만으로 밖에서 쓰면 거부한다. `C#()::x`로 써야 한다(8.25.1, sv_class_param_scope_res, _static_call, _static_inherit). 정의되지 않은 forward typedef도 거부한다(6.18). `type(a) == type(b)`는 동등이 아니라 일치로 본다(6.23, 6.22.1). `$ungetc`는 성공하면 0이다(21.3.4.1).
- 객체의 `srandom()`은 실제로 시드를 정한다(Icarus는 경고하고 무시한다, br_gh439). rand로 선언한 unpacked 구조체는 rand가 붙은 멤버만 난수로 만들고, `new`마다 스레드의 난수를 하나 쓰며(18.4, 18.14.3 [기억]), `rand_mode(2)`는 인자가 `bit`라 끈다(18.8).
- 제약(Icarus는 풀지 않는다): 식에 x, z가 끼면(상태 변수의 x, 0으로 나누기) 오류로 멈추지 않고 그 해를 만족하지 않는 것으로 본다(18.3은 오류라고만 한다). `x ? a : b`의 조건이 x일 때처럼 일부 비트만 x여도 값 전체를 x로 본다. randomize()가 실패하면 이유를 `WARNING:`으로 찍는다. `local::`은 `randomize() with` 밖에서 오류다(18.7.1). 범위를 벗어난 인덱스도 x이므로 해가 아니다. 배열의 크기는 원소보다 먼저 정하되(18.5.8.1), 그 크기로 원소를 풀 수 없으면 실패하지 않고 다른 크기를 다시 고른다(표준은 순서만 정한다). 위쪽이 열린 크기(`size() > 3`)는 가장 작은 값과 10000 사이에서 고른다(표준에는 한계가 없다).
- soft와 dist(Icarus는 풀지 않는다): 담긴 객체의 soft는 담는 객체의 것보다 우선순위가 낮다(18.5.14.1 [기억]). 가중치가 0인 dist 항목의 값은 나오지 않고, 음수 가중치는 경고하고 0으로 본다. `default :/ w` 항목(1800-2023)도 받는다. dist의 항목은 다른 제약으로 막히지 않은 것 가운데서 가중치대로 뽑으므로, 제약이 항목의 값 일부만 막으면 그 항목의 비율은 그대로고 남은 값이 나눠 갖는다(표준은 제약이 있을 때의 비율을 정하지 않는다). `solve a before b`는 a를 "a가 가질 수 있는 값" 가운데서 고르게 뽑는다. `solve ... before`의 순환은 오류가 아니라 실행할 때 경고다. 제약이 바뀌어 randc의 남은 값으로 풀 수 없으면 실패하지 않고 새 순환을 시작한다(18.4.2는 순환이 끝나면 새로 시작한다고만 한다). 제약 안의 함수 호출(Icarus는 풀지 않는다, 18.5.12): 인자의 변수를 정할 때 호출이 없는 나머지 제약은 함께 푼다(표준은 "우선순위가 높은 변수만 든 제약"을 먼저 푼다고 하므로 `x < y`처럼 낮은 변수가 낀 제약은 보지 않아 실패가 더 많다. 우리는 그 제약도 만족시킬 수 있는 값만 고른다). 순서의 순환은 오류가 아니라 실행할 때 경고고 인자들을 함께 정한다. 사용자 함수뿐 아니라 논리식으로 펴지 못하는 system function에도 같은 순서를 쓴다.
- Verilog-AMS(약 15개), `$vpi_tree`, 새 버전 문구(eofmt_percent, br_gh1242 등)는 지원하지 않는다.
