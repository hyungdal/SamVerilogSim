# 타이밍 체크 구현 설계 (세션 5에서 조사만 끝남, 코드는 아직 없음)

구현이 끝나면 남길 내용만 DESIGN.md로 옮기고 이 파일은 지운다. **[원문 미확인]**은 IEEE 1800-2017 31장을 기억으로 적은 것이다(저장소에 표준 문서가 없다). **[소스]**는 Icarus 개발판 소스(ext/iverilog/vvp/tchk.cc, elaborate.cc 8480~9330줄)나 ivtest에서 확인한 것이다.

## 코드에 넣을 자리
- 새 파일 `src/tcheck.cpp`(Makefile은 `src/*.cpp`를 모두 빌드한다). `Elab::bindSpecify`(src/specify.cpp:67)의 "not supported" 경고를 `bindTiming(s, x)` 호출로 바꾼다. `bindSpecify`는 `-gspecify`가 없으면 맨 앞에서 return하므로, 지연 신호 연결은 그 전에 해야 한다.
- `finishSpecify()`(src/net.cpp의 finishNets가 부름)에서 지연을 풀고 감시를 등록한다. 이 함수는 `specPorts`가 비면 바로 return하니 그 앞에서 부른다.
- `scanDrives`(src/elab.cpp:394)에 지연 신호 단자의 `noteDrive`를 더한다. 선언하지 않은 이름이면 부르지 않는다(암시 net이 생긴다).
- src/sim.cpp의 `sim.started = true` 직전에 모든 스트림의 이전 값을 사건 없이 맞춘다. 그 전의 `fire()`는 값만 맞추고 사건으로 세지 않는다.
- 노티파이어·숨은 변수 쓰기: `lowerL(bx)->loc(nullptr, l)` 뒤 `storeInt`/`storeV2`. 지연 신호: 숨은 Symbol(Var)+Signal을 만들어 `contAssign(net, symRef(숨은 변수))`, `cas.back()->imm = true`. 한계값: `bindC` 뒤 `scaleDelay`. 같은 시각 끝으로 미루기: `sim.react.push({runnable, 0, false})`.

## 구조
- **TStream** : Waiter, Runnable. (Scope, Symbol, leaf, lsb, 폭)마다 하나. 키는 Signal이 아니라 Symbol이다: 같은 변수에 이은 두 포트도 지연이 따로다(setuphold_delayed_aliases). 바뀔 때마다 (도착 시각, 원래 시각, 값)을 큐에 넣는 transport 지연(짧은 펄스도 통과: setuphold_delayed_data_burst). 도착하면 지연 신호를 먼저 갱신하고 체크에 알린다.
- **TChk** : 종류, 단자 2개(전이 마스크, 조건), 한계, 마지막 시각, notifier, stamp/check 조건. 전이 번호 = 이전*3+다음, z는 x로 본다. 에지 없는 단자는 값이 바뀌면 사건, 벡터의 에지는 LSB. 두 단자가 같은 스트림이면 사건 하나로 처리한다.
- 판정은 도착 순서로 하되 **원래 시각**으로 계산한다. x = 데이터 시각 - 기준 시각, s = setup 쪽 한계, h = hold 쪽 한계(없으면 0)일 때 위반은 `-s < x < h`. x == 0은 s>0 && h>0이거나, s==0 && h>0이고 데이터 사건이 나중에 처리될 때만 위반.
  - `$setup`·`$removal`은 s만, `$hold`·`$recovery`는 h만, `$recrem(ref, data, recovery, removal)`은 h=recovery, s=removal. `$setup`은 인수 순서가 (data, ref)다.
- 같은 시각에 데이터가 먼저 처리된 `$hold`는 위반이 아니다[소스: setup_hold_hdl_slots의 reverse].
- `$width`: 시작 전이의 반대 전이에서 threshold < 폭 < limit. 조건은 두 전이 모두에 적용[소스]. `$period`: 간격 < limit.
- `$skew`: 데이터 사건마다 간격 > limit이면 위반. 같은 시각의 두 사건은 순서와 상관없이 위반이 아니므로 판정을 react로 미룬다. `$timeskew`·`$fullskew`는 기본이 타이머 방식(한계가 지나면 바로 보고하고 쉰다), event_based_flag와 remain_active_flag로 바뀐다 [원문 미확인].
- `$nochange`: (앞 에지 - start) < 데이터 < (뒤 에지 + end), 끝점 제외. 기준은 posedge나 negedge만 [원문 미확인].

## 음수 한계와 지연 신호 (31.9)
- 모듈 인스턴스마다 한계 두 개짜리 체크를 모아 지연을 정한다. 기준 지연 r, 데이터 지연 d에 대해 `r >= d + (s ? 1-s : 0)`, `d >= r + (h ? 1-h : 0)`를 0에서 시작해 최장 경로로 푼다. h=-62면 d=63틱[소스와 일치: timing_delayed_bit_signed]. 음수가 없으면 모두 0, s와 h가 모두 0 이하인 체크는 뺀다.
- 풀리지 않으면 경고하고 절댓값이 가장 작은 음수 한계를 0으로 바꿔 다시 푼다 [원문 미확인: "smallest negative limit"의 뜻]. s+h <= 0이면 경고하고 음수를 0으로, 1틱이면 위반이 날 수 없다고 경고만[소스].
- skew 세 종류는 원래 신호를, 나머지는 지연된 신호를 쓴다 [원문 미확인]. timestamp_cond는 시각을 기록할 때, timecheck_cond는 판정할 때 본다[소스: paired_timing_gate_history].
- 지연 신호가 여러 체크에 나오면 드라이버는 하나다($countdrivers로 검사). 원본이 다르면 오류. 변수, 범위 밖 비트(128비트 색인 포함), 폭이 다른 것도 오류. `-gspecify`가 없어도 지연 0으로 잇는다.
- SDF(다음 작업)가 한계를 바꾸면 다시 풀 수 있게 풀이 함수를 따로 둔다.

## 조건, notifier, 메시지
- 조건은 `sig`, `~sig`, `sig ===/!==/==/!= 0이나 1`만 받고 `&&`, `!`, 상수가 왼쪽인 것, x·z 비교는 오류(여러 신호는 specify 밖에서 합치라고 안내). 벡터는 LSB. x면 `==`·`!=`만 참이고 `===`·`!==`·`~`·없음은 거짓 [원문 미확인, 31.7]. Icarus는 `!==`도 참으로 본다(pulse_cond_four_state의 wcn0, wcn1).
- notifier는 그 모듈에 선언한 1비트 변수. 0->1, 1->0, x->1, z는 그대로[소스].
- 메시지[소스]: `Timing violation: $setup at %g (module units), interval=%g limit=%g, 파일:줄, scope=계층`. `$setuphold setup|hold`, `$recrem recovery|removal`, `$width`는 `width= limit= threshold=`, `$period`는 `period= limit=`. 음수 한계의 interval과 limit은 원래 시각 기준으로 낸다.

## 거부할 것과 받을 것
- 오류: 계층 이름 단자(interface 포트는 허용), 상수가 아닌 한계, `$setuphold`·`$recrem`·`$nochange` 밖의 음수 한계, 에지 없는 `$width`·`$period`, notifier만 있고 threshold가 없는 `$width`, 인수 개수, 모르는 체크 이름.
- 표준이 허용해 받을 것(vvp의 CE가 NOERR로 남는다. HANDOFF의 차이에 적을 것): 벡터 단자(`*_hdl_vector*_fail`. timing_delayed_bit_*vector_fail은 지연 신호와 폭이 달라 거부), 비트·부분 선택 단자(`*_selected_fail`, setuphold_hdl_selected_fail은 범위 밖이라 거부, timing_delayed_bit_*reference_fail), `edge [..]` 단자(`*_edge_data_fail`, `*_edge_reference_fail`, width_hdl_edge_unsupported), `EN == 1'b1` 조건(setuphold_hdl_data_condition_fail).

## 확인 방법
- `tools/why.py -n 5 vvp '^(setup|hold|width|period|rec|removal|timing|paired|vlog95_delayed)'`. 이름상 관련된 vvp 실패는 약 120개이고 `recrem_*sdf*`, `setuphold_sdf_*` 등 SDF가 필요한 것은 다음 작업에서 통과한다.
- VPI가 필요해 채점에서 빠진 비-SDF 테스트 약 130개도 쓸 만하다. `$sh_watch`, `$rr_watch`, `$shc_watch`, `$pulse_watch` 인수에 종류, 횟수, 위반 시각이 있으므로, 이 호출을 뺀 사본을 돌려 `Timing violation:` 줄의 시각과 비교하는 스크립트를 만든다(채점기는 바꾸지 않는다).
