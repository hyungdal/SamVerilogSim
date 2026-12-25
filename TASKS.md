# TASKS

형식: `- [ ]` 할 일, `- [x]` 끝. 괄호 안은 관련 ivtest 이름. M2의 분류는 테스트 원본과 Icarus 출력 차이를 보고 한 것이라, 디버깅으로 확정한 원인은 아니다.

## 끝난 것
- [x] M0 계획, 채점기, 저장소 규칙
- [x] M1 전처리기, lexer, parser
- [x] M2 elaboration, 식·문장 코드 생성, 스케줄러, net·gate·UDP, system task, VCD, 첫 채점 1550/1776
- [x] M2 거부 검사, 식 계산, 이름과 선언, 시각 0 순서: 1680/1776

## M2 Verilog-2005 (끝: 1757/1776, SDF 일부만 남음)
실행 순서
- [x] 시각 0 순서를 docs/DESIGN.md 규칙대로 (pr1956211 br_ml20190806a pr243 pr590 pr596 pr693 pr812 pr985 pr1002a pr2043585 pic)
- [x] `@*`에서 begin-end 블록이나 for 문이 스스로 쓰는 변수는 감시 목록에서 빼기 (br1000)
- [x] 단순 alias 연속 대입은 큐를 거치지 않고 바로 전파
- [x] 함수 안의 `disable 블록`이 무한 반복 (constfunc9 constfunc10 disblock2)
- [x] static 함수의 중첩 호출: 인자를 모두 계산한 뒤 slot에 저장 (fr47)

이름과 선언
- [x] 기본 timescale 1s/1s (br_gh156 pr1403406 resetall)
- [x] 선언 중인 이름은 자기 범위식에서 숨기기: `input [w-1:0] w` (br961)
- [x] `task이름.변수` 계층 참조 (ldelay1 ldelay3 pr1988310 pr307a scope5)
- [x] 이름 있는 블록·task 안의 parameter와 그 defparam (scoped_events)
- [x] generate 블록 안에서 자기 블록 이름으로 시작하는 defparam (pr3557493)
- [x] 인스턴스 이름이 붙은 generate loop의 상위 신호 참조 (pr3409749: `top.pass`)
- [x] 포트 목록 없는 모듈의 `output reg a` 허용 (module_output_port_var2), 폭이 다른 net 재선언은 경고 (pr1723367)
- [x] pullup/pulldown 단자 여러 개 (pr1787423 pr1787423b pr2834340 pr2834340b), UDP 이름 연결에서 빠진 포트 (udp_dff)
- [x] procedural assign/deassign의 비트·부분 선택 (assign3.2E assign_deassign_pv)
- [x] `inout` 양쪽이 같은 net인 모듈 `id(a,a)` (inout br_gh1178b br_gh1178c)
- [x] `$countdrivers` (countdrivers1~5), `$dumpvars`의 배열 원소 인자와 중복 처리 (array_word_check, dump_memword·vcd-dup은 HANDOFF의 차이 참고)
- [x] force 대상이 범위 밖 상수 인덱스일 때 crash (array_lval_select4a)

식 계산
- [x] `{a}`, `$signed(a+b)`, `$unsigned()` 안쪽은 바깥 폭·부호의 영향을 받지 않게 (pr2823711 pr2922063 pr2922063a pr2922063b)
- [x] `**`의 부호는 왼쪽 피연산자만 따르고, 음수 밑의 넓은 거듭제곱 값 수정 (pr2352834)
- [x] 부호 있는 64비트 `%`가 x를 냄 (pr2986528), 상수에 대한 범위 밖 비트 선택은 x (pr2913927)
- [x] 폭이 다른 case 항목의 부호 확장 (mixed_width_case constfunc13), `3'bx11` 항목 (case3.8D)
- [x] 0번 반복 `{0{f()}}` 안의 함수도 한 번 실행 (concat3 concat4)
- [x] 상수 함수 실행 중 `$display` 출력 막기 (constfunc13)
- [x] 문자열 parameter를 `$display(p)`에서 문자열로 (param_string)
- [x] `parseBased`: `_`와 x/z가 섞인 수 (readmemb1~3 pr704 scanf4 pr2202706c)

NBA, 지연, 강도
- [x] `<= @(event)`가 실행되는 자리에서 바로 기다리기 (nb_ec_*와 pv_wr_vec4_nb_ec는 HANDOFF의 차이 참고)
- [x] net 선언 대입의 지연과 변수 지연 (delay5 delay_var real_delay)
- [x] specify 경로 지연, `$sdf_annotate`, `=>` 폭 검사
- [x] x 제어 스위치의 강도 (cmos switch_primitives pr1787394a/b), 강도만 바뀔 때 다시 계산 (resolv1), tran에 force (pr2937417b/c), tranif 지연 (pr2941939 pr3499807)
- [x] 폭이 다른 포트 연결과 방향 강제 (pr1752353 pr2121536 br_gh127c/d/f pr3194155)

system task
- [x] `$itor`·실수 출력 반올림, `%G` `%E`, `$ferror`, `$fread` `$readmem` `$writemem` 인자 검사, `$fscanf %u %z`, `$q_exam`의 x 값, `%s`의 0 문자, `$printtimescale`, `$urandom`
- [x] `-g2005`에서도 `logic` 키워드 (br_gh1178b/c), 부호 없는 문맥의 상수식 (pr1823732), x가 든 부분 선택 (undef_lval_select*), VCD에 parameter

타이밍 체크와 SDF
- [x] `$setup $hold $setuphold $recovery $removal $recrem $skew $timeskew $fullskew $width $period $nochange`와 notifier, 음수 한계와 지연 신호 (pr1520314, vvp 82개)
- [x] SDF TIMINGCHECK (`tools/run_tchk.py --sdf`: 237개 중 200개 통과, 나머지는 HANDOFF의 차이 참고)
- [x] SDF COND의 상수 표기와 이스케이프 이름, 계층 이름 거부, 구문 오류 뒤 계속 읽기 (sdf_cond_* 5개, sdf_instance_malformed. 남은 3개는 HANDOFF의 차이 참고)
- [x] SDF INTERCONNECT, PORT: `-ginterconnect`의 포트 버퍼에 비트별 지연 (sdf_interconnect*, sdf_escaped_*, br_gh1248 등 vvp 32개. sdf_interconnect_declared_bit는 HANDOFF의 차이 참고)
- [x] `-ginterconnect`에서 output 포트에 이은 스트리밍 연결(`.q({<<{a,b}})`)의 비트 순서: 스트리밍(과 대입 패턴, 형 변환)이 든 연결에는 포트 버퍼를 두지 않고 전처럼 잇는다(`plainConn`, tests_agent/port_stream_ic.sv)
- [ ] SDF의 남은 것: 여러 드라이버 net에서 출발 포트마다 다른 INTERCONNECT 지연, inout·식 연결 포트의 부하, NETDELAY, PATHPULSE$와 SDF의 펄스 한계, RETAIN, TIMINGENV

거부해야 할 코드
- [x] vlg의 NOERR. 남은 것은 event_array(HANDOFF의 차이 참고)
- [x] sv와 vvp 목록의 거부 검사(남은 것은 HANDOFF의 차이 참고)

- [x] 고친 기능마다 tests_agent/에 작은 테스트 추가(거부 검사는 tests_agent/reject/), `./verify.sh`로 채점

## M3 SV 설계 기능 (ivtest sv 897/918, vvp 1387/1565)
- [x] 큐 상한과 색인 검사, 중첩 모듈·프로그램, package export, 문자열의 0 문자, 레이블 어서션, 이름 있는 반복문
- [x] 이름은 선언된 뒤에만 보이게(6.21), 컴파일 단위(`-u`), 복합 대입 첨자 한 번 계산, 2-state 대상의 x/z 제거
- [x] 변수의 혼합 구동 검사(6.5), modport·const·ref 검사, 이어 붙인 포트의 방향별 연결
- [ ] vvp에 남은 작은 것: HANDOFF의 차이가 아닌 것은 vlog95_*, sv_type_identifier_dim_unpacked_fail, always4A
- [x] 매개변수 클래스의 속성을 클래스 밖에서 읽고 쓰면 다른 자리를 건드리던 것(세션 22). 원인: `findMember`가 클래스를 배치(`layout`)하기 전에 심볼을 찾아 돌려줘서, 밖에서 먼저 쓰인 특수화는 속성의 자리(`idx`)가 아직 0이었다(모든 속성이 0번 자리를 가리켰다. 메서드 안은 배치 뒤에 묶여서 맞았다). 찾기 전에 배치하게 고쳤다. 테스트: tests_agent/cprop_basic, _edge, _inherit, _state, _mix, reject/cprop_local, cprop_missing.

## M4 SV 검증 기능 (sv-tests 897/1028)
- [x] class: 특수화, 상속, 가상·pure·interface class, static, 얕은 복사, 범위 밖 정의
- [x] virtual interface
- [x] mailbox, semaphore, process (내장 `package std`, src/std.cpp), local·protected 생성자 검사
- [x] tagged union과 `matches`, unpacked union (src/pattern.cpp)
- [x] randsequence (src/randseq.cpp). production의 인수는 input만 된다
- [x] 형 비교(6.23), 배열 slice 대입, `$ungetc` 반환값, 커버리지 함수(SV_COV_NOCOV 반환), 8.25.1·8.26.6·6.18 검사
- [ ] sequence event (9.4.2.4, SVA와 함께)

## 이후 단계
- [x] M5-1 randomize 뼈대: rand/randc, pre/post_randomize, rand_mode, constraint_mode, srandom·randstate, `std::randomize` (src/rand.cpp, tests_agent/rand_*.sv. 제약은 경고하고 무시한다)
- [ ] M5-2 제약 풀이기 (src/cons.cpp, src/sat.cpp. 설계는 DESIGN.md "제약 풀이")
  - [x] 1a 뼈대와 식 제약: 제약 바인딩, with 절의 이름 찾기(18.7, `local::`, `with (이름 목록)`), 식·`inside`·`->`·`if-else`, 객체 멤버의 제약, 비트 단위 SAT 풀이, 풀 수 없으면 0, randomize(null)과 std::randomize() with (tests_agent/cons_*.sv, reject/cons_*.v, 퍼저 tools/fuzz_cons.py)
  - [x] 1b 배열: `foreach`, 동적 배열·큐의 `size()` 제약(18.5.8.1), 배열 축약 메서드(18.5.8.2), `unique`(18.5.5), 난수 변수로 고르는 인덱스 (tests_agent/cons_foreach.sv, cons_array.sv, cons_size.sv, reject/cons_foreach_*.v, cons_unique_*.v, 퍼저의 `--arr`)
  - [x] 1c 분포와 순서: `dist`의 가중치(18.5.4), `solve ... before`(18.5.10), `soft`와 `disable soft`(18.5.14), 제약이 걸린 randc의 순환(18.4.2), randc를 solve·soft·dist에 쓰면 거부 (tests_agent/cons_soft.sv, cons_dist.sv, reject/cons_solve_randc.v, cons_soft_randc.v, cons_dist_randc.v, 퍼저의 `--soft`)
    - 남은 구석: 난수 조건 아래의 `disable soft`(경고하고 무시), 난수에 기대는 dist 가중치(경고), `solve ... before`의 순환은 실행할 때 경고만 한다(컴파일 오류가 아니다), `[lo:hi] := w`의 lo·hi가 난수면 값의 수를 1로 센다, 16비트 randc에 제약이 걸리면 순환 끝 무렵 호출마다 막는 절이 6만 개쯤 된다
  - [ ] 1d 나머지 (세션 14에서 여섯 조각으로 나눴다)
    - [x] 1d-1 난수 인자의 함수 호출(18.5.12): 인자의 변수를 먼저 정해 상태로 굳힌다. output·inout·ref 인자의 함수는 거부 (tests_agent/cons_func.sv, reject/cons_func_output.v, 퍼저의 `--fn`)
      - 남은 구석: 순환은 오류가 아니라 경고다. 함수가 인자가 아닌 난수 멤버를 직접 읽으면 randomize() 전의 값을 본다(표준대로지만 경고는 없다). 객체 핸들 인자도 같다. dist의 가중치나 배열 메서드의 with 절 안의 호출은 따로 시험하지 않았다
    - [x] 1d-2 난수 지수의 `**`: 지수 비트마다 제곱을 곱하는 회로, 음수 지수와 0의 음수 제곱(x) (tests_agent/cons_pow.sv, 퍼저의 `power`)
    - [x] 1d-3 연관 배열의 난수 인덱스 (세션 17. `CS::places`가 있는 키마다 `eqKey`로 "인덱스 == 키" 조건을 낸다. 없는 키는 x. tests_agent/cons_assoc.sv, 퍼저 `--arr`의 am, ra)
    - [x] 1d-4 드문 해의 분포와 속도 (세션 18. `CS::pick`의 `aim`·`near`·`walk`, 어려운 변수 미루기, 첫 풀이의 한도 늘려 가기. 32비트 `x % 1000 == 3` 5.6 → 1.4ms, 64비트 8.7 → 1.3ms, `x % y == 17` 83 → 15ms. tests_agent/cons_sparse.sv)
      - 남은 구석: 한 토막에 함께 든 해는 절반쯤 나온다(16비트 `x % 1000 == 3`의 3과 1003). 16비트 `x * x == y`는 1.0 → 1.2ms로 느려졌다(원인 모름). 떨어진 구간 둘은 크기 비율대로 나오지 않는다(`{[5:1000], [70000:70010]}`이 94:6)
    - [ ] 1d-5 호출 사이에 펼친 논리식 재사용, 큰 배열의 속도 (세션 19에서 셋으로 나눴다. 남은 것은 1d-5b와 1d-5c 아래)
      - [x] 1d-5a 굳힌 뒤 묶음 다시 나누기 (세션 19. `CS::resplit`, `Sat::split`, 첫 풀이의 두 번째 시도는 0 방향. 호출당: 사슬 1000개 0.48 → 0.20초, 3000개 2.6 → 1.0초, 사슬에 `a[idx] > 10`을 더한 것 121 → 16~29초, 바이트 64개의 `sum() == 100` 8~58 → 0.4초, 8비트 64개의 `unique` 0.10초 그대로. tests_agent/cons_big.sv, cons_big_state/cross/edge/mix.sv)
      - [x] 1d-5b 갈라지지 않는 큰 묶음의 값 고르기 (세션 20. 축약 메서드를 트리로 더하기, sum()의 마디를 원소보다 먼저 결정하기(`Sat::first`), 값을 고르는 변수 둘레부터 결정하기(`CS::focus`), 난수 인덱스 변수를 먼저 정하기(`idxVars`). 호출당: 바이트 128개의 합 100이 22 → 0.02초, 256개는 5분 넘게 → 0.05초, 1024개 0.4초. 사슬 1000개에 `a[idx] > 10`은 1.0 → 0.28초(세션 19가 적은 16~29초는 다시 나오지 않았다). 시간과 설계는 DESIGN.md "축약 메서드". tests_agent/cons_tree_sum/edge/ops/state/mix/idx.sv)
        - 남은 것(고치지 않았다): (1) 풀이 한 번이 묶음 전체에 비례해서(힙을 새로 만들고 모든 변수를 결정한다) 값을 실제로 고르는 변수가 많으면 원소 수의 제곱이다. 바이트 1024개의 합 16000이 호출당 3초, 100000이 8초. 지난 답을 그대로 두고 바뀐 가지만 다시 푸는 방법이 필요하다. `focus`도 변수마다 트리 전체를 다시 매긴다. (2) 7비트 70개의 `unique`와 `sum() == 가장 작은 합 + 20`은 호출당 11초(40개에 가운데 합이면 0.06초). (3) 부호 있는 32비트 원소의 사슬(`a[i] < 1000`, `a[i] >= a[i-1]`, 1000개)은 호출당 2.6초로 부호 없는 것(0.2초)의 13배다. 인덱스와는 상관없고 세션 19 빌드도 같다. 원인은 보지 않았다(추정: 원소마다 32비트를 다 묻는 `bound`). (4) product의 마디는 먼저 결정하지 않는다. 뺄셈이 낀 긴 식(`a + b - c + d + …`)은 `+`로만 이어진 부분만 묶인다.
        - [x] 세션 23: (4)의 손으로 쓴 긴 덧셈. 같은 문맥 폭의 `+`로 이어진 항이 넷 이상이면 sum()과 같은 트리로 더한다(`CS::plusTerms`, `CS::fold`). 바이트 128개의 합 100이 호출당 30 → 0.02초. tests_agent/cons_add_basic/edge/shape/state/mix/big.sv, 퍼저에도 긴 덧셈을 넣었다
        - 세션 23의 실측으로 (3)의 추정은 틀렸다: 부호나 `bound` 때문이 아니라 값의 범위가 넓어서다(부호 없는 `a[i] < 32'hf0000000`도 같다). `a[i] < 1000`이면 이웃을 굳힐 때 윗자리가 전파로 정해져 대부분의 변수가 풀이 없이 정해지고(변수당 0.8번), 넓으면 변수당 10번쯤 푼다(후보 3번은 거의 실패). 원소 1000개에서 호출당 1.9초의 내역: 풀이 0.8초(그중 처음의 전체 풀이 0.25초), `resplit`의 `Sat::split` 0.4초, 펴기 0.25초. 풀이 한 번은 평균 160µs로 이미 묶음이 작다(무작위 순서로 굳혀 사슬이 반씩 갈라진다)
        - [x] 세션 24: (2)의 `unique`와 빠듯한 합. 원인은 "서로 다른 n개의 합은 0+…+(n-1) 이상"을 풀이기가 세어서 알아내야 하는 것(첫 풀이 conflict 10만, 후보마다 한도 소진). 값을 크기순으로 둔 `s[j] = j + d[j]`를 따로 두고 `Σa = Σd + n(n-1)/2`로 잇는다(`CS::sortedView`, DESIGN.md "unique와 합"). 느슨한 합에서는 손해라 먼저 전처럼 풀고 어려울 때만 켠다. 7비트 70개 + 20이 호출당 13~17 → 1.5초, 8비트 100개 + 300은 시간 초과 → 7초. tests_agent/cons_usum_basic/edge/signed/cond/state/mix/big.sv, 퍼저 `--uq`
          - 남은 것(고치지 않았다): 켜지는 조건은 "unique의 잎 전부를 꼭 한 번씩 더한 합"뿐이다. 일부만 더한 합, `item * 2` 같은 식의 합, 다른 변수까지 든 unique, 상태 원소가 낀 unique, 부호 있는 합과 없는 합이 함께 걸린 것, 합이 없는 빠듯한 unique(7비트 128개 순열은 값 고르기의 conflict가 호출당 1만)는 전과 같다. 잇는 절이 n·n·w개라 `n·n·w > 2^21`이면 쓰지 않는다(정렬 회로로 바꾸면 n·log²n). 가운데쯤의 합(7비트 70개의 4000)은 첫 풀이가 길어 정렬된 쪽으로 넘어가는 호출이 있고 그때는 전보다 느리다(0.5~0.7 → 1.4초). 정렬된 쪽의 d는 conflict 한도 100으로 정해 값이 덜 고르다
        - [x] 세션 25: (1)의 풀이 한 번이 묶음 전체에 비례하는 것. 큰 합(항 32개 이상, 뿌리의 값이 굳은 합)의 마디를 뿌리부터 먼저 굳혀 가지별로 묶음이 갈라지게 한다(`CS::prepTree`, `CS::nodeFirst`, `Sat::probe`, DESIGN.md "마디 먼저 굳히기"). 마디의 값은 풀이기에 범위를 묻지 않고, 항마다 전파만으로 본 범위를 더한 구간에서 가운데로 몰아 뽑는다. `Sat::split`은 갈라진 묶음에 걸친 배운 절을 지운다. 호출당(전 → 지금): 바이트 1024개의 합 100이 0.4 → 0.03초, 1000이 0.5 → 0.09초, 16000이 3.2 → 0.09초, 100000이 8 → 0.12초, 261000(가장 큰 합 근처)이 8 → 0.09초, 4096개의 합 300000이 0.67초, 10~100인 바이트 256개가 0.96 → 0.06초, -50~50인 int 300개가 9.8 → 0.45초. -1000~1000인 int 1500개는 한 번 푸는 실행이 2.1초다(고치기 전 빌드는 재지 않았다). 원소 값은 전에는 먼저 고른 것이 합을 다 가져가 나머지가 0이었고 지금은 평균 둘레에 퍼진다. tests_agent/cons_node_basic/edge/signed/mix/state/big/fail.sv
          - 남은 것(고치지 않았다): (가) 범위가 0에서 시작하지 않으면 2배, 음수에서 시작하면 3~4배 느리다(int 1500개를 한 번 푸는 실행 시간: 0~2000은 0.57초, 1~2001은 1.09초, -1000~1000은 2.1초. 원인은 보지 않았다. 추정: 오른쪽 가지의 가장 작은 값을 부모에 더하는 회로와 부호 비트의 결정 방향). (나) 뿌리가 굳지 않은 합(`sum() < k`, 다른 난수 변수와 같은 합), 폭에서 잘려 도는 합, solve-before·randc·함수 인자 단계·정렬된 쪽이 있는 제약에는 쓰지 않는다(전과 같다). (다) 원소끼리 모두 이어진 제약(사슬, unique)은 갈라지지 않아 전과 같다(마디 하나를 헛되이 고른다: 사슬 200개 세 번이 1.5 → 1.2초로 느려지지는 않았다). (라) 값 집합에 빈 곳이 많으면(`inside {1, 5, [40:60], 200}`) 구간이 실제보다 넓어 마디 고르기가 한도(conflict 200)를 넘겨 실패하는 마디가 있다(그 아래는 전의 방식).
          - 세션 25에 테스트를 쓰다 본 것(이번 일과 무관, 고치지 않았다. 고치기 전 빌드도 같다): (1) **버그(세션 27에 고쳤다, 아래)**: 객체 배열의 `o.sum() with (int'(item.v)) == t`는 그 객체의 첫 randomize()에서만 `item.v`를 상태로 본다(값이 0이라 t가 0이 아니면 실패한다. 두 번째 호출부터는 풀린다. 원소 4개에서도 같다. tests_agent/cons_tree_state.sv는 첫 호출의 목표가 0이라 못 잡았다). (2) 같은 배열의 겹치는 두 합에서 풀 수 없는 경우(`a.sum() == 100`과 짝수 자리만 더한 합 `== 101`)는 40초 안에 끝나지 않는다(원소 40개에서도).
        - [x] 세션 31: 세션 25의 남은 것 (가)(0에서 시작하지 않는 범위가 느리다). 원인: `prepTree`가 오른쪽 가지의 가장 작은 값 lo가 0이 아닌 마디마다 넣는 `왼쪽 <= 부모 - lo` 회로를 32비트 전체로 만들어 마디당 SAT 변수가 246개 늘었다(int 1500개: 0~2000은 변수 36.9만 개, 1~2001은 73.8만 개. conflict 수는 343~403으로 같다. 풀이와 `split`이 변수 수에 비례한다). 고친 것: (1) 두 값이 모두 [왼쪽의 lo, 부모의 hi - lo]에 있으므로 그 구간이 들어가는 가장 좁은 부호 있는 폭의 아랫자리만 견준다. (2) 이미 굳은 비트는 상수로 접는다. (3) 올림과 견주기를 자리마다 다수결 게이트 하나로 만든다(`CS::Maj`. 전에는 자리마다 변수 7개쯤, 지금 3개). (4) 좁은 폭의 맨 윗자리가 부호 비트의 결정에서 전파로 나오도록 항에도 구간 절을 넣는다(`within`. 없으면 0을 걸친 범위가 끝나지 않는다). 변수 73.8만 → 46.8만 개. int 1500개를 한 번 푸는 실행의 CPU 시간(전 → 지금): 0~2000 0.51 → 0.48초, 1~2001 1.13 → 0.75초, 1000~3000 1.34 → 0.80초, -3000~-1000 1.26 → 0.82초, -1000~1000 2.2 → 1.6초. tests_agent/cons_node_big.sv 7.0 → 6.0초. tests_agent/cons_off_basic/edge/mix/state/fail/dist.sv
          - 검증: 변이 넷(폭을 한 비트 좁힘, 부등호를 엄격하게, 음수 쪽 끝을 폭에서 뺌, 부호 없이 견줌)을 새 테스트가 모두 잡는다. `tools/fuzz_all.sh`는 보통 빌드와 `-DCONS_NODE_MIN=2 -DCONS_PREP_MIN=2`의 cons.o + `-DSAT_TAPE_MIN=0`의 sat.o 빌드에서 68줄 모두 `fails=0 warn=0`. 그 빌드의 verify.sh 251/251, cons_off_*와 cons_node_*는 `VSIM_CONS_NOMEMO=1`에서도 기대 출력과 같다.
          - 남은 것(고치지 않았다): (가) 0을 걸친 범위(-1000~1000)는 아직 0~2000의 3배다. 회로 때문이 아니라 부호 확장 비트 때문이다: 마디와 원소의 윗자리가 상수로 굳지 않아 뿌리 묶음의 열린 변수가 48.4만 개다(1000~3000은 19.6만 개). `split`과 풀이가 그만큼 든다. 고치려면 합의 트리를 만들 때(`fold`) 항의 범위를 먼저 알아 덧셈의 폭을 좁혀야 한다(지금은 트리를 다 편 뒤에 `prepTree`가 범위를 구한다). (나) 범위가 큰 상수에서 시작하고 좁으면(100000~100003) 폭은 상수의 크기로 정해져 넓다(굳은 비트를 접어 변수는 늘지 않는다).
          - 세션 31에 테스트를 쓰다 본 것(이번 일과 무관, 고치지 않았다. 고치기 전 빌드도 같다): (1) **버그**: 큰 합에서 원소 대부분이 상태로 굳고 남은 두 원소가 트리의 서로 다른 가지에 있으면 가능한 조합의 일부가 나오지 않는다(원소 48개, 범위 5~9, a[0]과 a[47]만 남기고 합 14: 다섯 조합 가운데 셋만 나온다. -2~2에서 a[32], a[33]이 아닌 a[31], a[32]를 남기면 넷 가운데 둘). `nodePick`의 퍼짐(구간 폭의 1/√(12k))에서 k가 굳은 원소까지 세는 탓으로 보인다. (2) 항이 원소의 식인 int 합이 느리다: -9~20인 int 100개의 `b.sum() with (item - 1) == t` 3.7초, `item * 3` 8초, `item * 3 - 1`에서 풀 수 없는 목표(3으로 나눈 나머지가 안 맞는다)는 20초 안에 끝나지 않는다. `int'(item) + 100`인 바이트 100개는 0.25초다. 원인은 보지 않았다. (3) 가운데가 빈 값 집합(`inside {[-40:-30], [30:40]}`, 128개)의 합은 여섯 번에 3.6초다(세션 25의 남은 것 (라)).
        - [x] 세션 28: (3)의 범위가 넓은 사슬. 값의 확인을 미룬다(`CS::span`, `passes`, `fresh`, `Sat::fits`, DESIGN.md "확인 미루기"): 전파만으로 본 범위에서 후보를 뽑고, 후보가 전파에서 충돌하지 않으면 풀지 않고 굳힌다. 묶음은 끝에 한 번 확인하고, 첫 풀이도 미룬다. 막다른 값이었으면 난수 상태를 되돌려 미루지 않고 다시 푼다(그 결과는 `VSIM_CONS_NOLAZY=1`과 같다). 호출당(CPU 시간): `a[i] < 1000`, `a[i] >= a[i-1]`인 int 1000개 1.48 → 0.27초, 3000개 4.9 → 0.89초, 부호 없는 32비트 0.18 → 0.10초, 64비트 600개의 엄격한 사슬 2.2 → 0.27초, 바이트 64개의 `unique` 0.10 → 0.013초, 16비트 100개의 `unique`와 값 110개짜리 범위 2.0 → 0.47초. 채점 점수는 그대로. tests_agent/cons_lazy_basic/edge/mix/state/fail/dist.sv
          - 쓰지 않는 곳: 두 난수 값의 덧셈이 든 묶음(곱셈, 나눗셈, 뺄셈, 합의 트리 포함. `CS::tough`), SAT 변수 512개 미만의 묶음, 배열의 크기, randc 변수, solve-before·함수 인자 단계·정렬된 쪽·마디 먼저 굳히기가 있는 호출. 이 경우는 전과 같은 길이고 결과도 전과 같다(tests_agent의 기존 제약 테스트 출력이 고치기 전 빌드와 같다)
          - 검증: 퍼저 기본·`--x`·`--fn` 시드 1~8, `--arr` 1~24, `--soft` 1~12, `--uq` 1~8을 보통 빌드, `-DCONS_LAZY_MIN=0 -DSAT_TAPE_MIN=0` 빌드에서 돌려 모두 `fails=0`, 경고 없음, 풀림/안 풀림 개수가 고치기 전과 같다. 그 빌드에서 cons*.sv, rand*.sv 70개의 출력이 `VSIM_CONS_NOMEMO=1`과 같다. `-DCONS_NODE_MIN=2 -DCONS_PREP_MIN=2 -DCONS_LAZY_MIN=0 -DSAT_TAPE_MIN=0` 빌드도 퍼저가 같고 verify.sh가 239/239다. 퍼저는 `tools/fuzz_all.sh [빌드]`로 한 번에 돌린다(세션 28에 더했다). 변이 15개 가운데 5개를 새 테스트가 잡는다(다시 풀기를 실패로 돌려주기, 범위의 아래 +1과 위 -1, 늘 가장 작은 값 뽑기, `fits`가 충돌 때만 되돌리기). 나머지 10개는 답이 달라지지 않는 것들이다: 끝의 확인이나 다음 풀이가 잡아 다시 풀기 때문이다(전파 확인을 빼기, 끝의 확인 빼기, 덧셈이 든 묶음도 미루기, 부호 없이 본 범위, 낡은 묶음을 다시 풀지 않기 등. 느려지기만 한다)
          - 해 보고 버린 것: (1) 범위가 좁을 때 후보만 그 안에서 뽑고 확인은 전처럼 풀기(풀이 수는 변수당 10 → 1번이 되지만 풀이 한 번과 `split`이 묶음에 비례해 5.8 → 4.3초에 그친다). (2) 미룬 확인이 실패한 제약 블록을 다음 4, 16, 64번 호출 동안 미루지 않기: 같은 시드의 결과가 그 사이의 호출에 따라 달라진다. (3) `Sat::probe`로 후보를 넣어 보기: 양쪽 다 충돌하면 "바라는 쪽"으로 표시하고 멈춰서 충돌을 놓친다(`fits`를 따로 만들었다). (4) 미룬 값이 있는 묶음의 확인 한도 4000: `x % y == 17`이 7배 느렸다(500으로 두고, 나눗셈이 든 묶음은 아예 미루지 않는다)
          - 남은 것(고치지 않았다. (가)는 세션 29에 했다, 아래): (가) 엄격한 32비트 사슬 1000개는 0.98 → 0.67초에 그친다. 무작위 순서로 굳히면 깊이 든 구간이 좁아져 사이의 원소가 들어갈 자리가 모자란 값이 나오고(전파는 자리를 세지 못한다) 그 호출(700개짜리에서 시드 12개 가운데 6개)은 통째로 다시 푼다. 배열 원소를 가운데부터 굳히는 순서면 깊이가 log2(n)이라 드물어질 것이다(추정. 분포가 달라지므로 해 보지 않았다). (나) 덧셈이 든 사슬(`a[i] >= a[i-1] + K`에서 K가 상태가 아닌 난수일 때, `a[i] - a[i-1] <= gap`)과 사슬에 걸린 작은 합은 미루지 않는다. 묶음이 아니라 "그 회로에 이어진 변수"만 가려내면 더 쓸 수 있다. (다) 남은 시간은 주로 식을 펴는 것과 범위를 보는 전파다(조건을 넓히기 전의 프로파일로는 각각 28%, 23%였다. 마지막 코드로는 다시 재지 않았다). (라) 64비트보다 넓은 원소는 범위의 폭을 견주지 않고 늘 범위 안에서 뽑는다
        - [x] 세션 29: 세션 28의 남은 것 (가), 엄격한 넓은 사슬의 막다른 값. 견주기의 결과가 정해진 것을 변으로 삼은 순서 그래프로 굳은 이웃 사이에 남은 원소 수만큼 후보의 범위를 좁힌다(`CS::ltc`, `orderGraph`, `tighten`, DESIGN.md "확인 미루기"의 "자리 세기"). 호출당(CPU 시간, 이 컨테이너에서 다시 잰 값): 엄격한 int 1000개 0.98 → 0.145초(전에는 거의 모든 호출이 다시 풀렸다), `inside {[0:3000]}`인 엄격한 int 1000개 2.3 → 0.12초. 엄격하지 않은 사슬(0.20초)과 64비트 엄격한 사슬 600개(0.20초)는 그대로(±5%). 채점 점수는 그대로. tests_agent/cons_gap_basic/edge/mix/state/fail/dist.sv
          - 검증: `tools/fuzz_all.sh`를 보통 빌드와 `-DCONS_LAZY_MIN=0 -DSAT_TAPE_MIN=0` 빌드에서 돌려 68줄 모두 `fails=0 warn=0`. 그 빌드의 verify.sh 245/245. 새 테스트 6개의 출력은 `VSIM_CONS_NOLAZY=1`에서도 같다. 변이 8개 가운데 7개를 cons_gap_dist.sv가 잡는다(아래 한계 +1, 위 한계 -1, 엄격한 변을 2로 세기, 엄격하지 않은 변을 엄격하게 보기, 부호를 안 보기, 거짓인 견주기의 방향 뒤집기, 조건부 견주기를 참으로 보기). 못 잡는 하나(굳지 않은 마디를 굳은 것으로 보기)는 한계가 어긋나 좁히지 않게 되어 느려지기만 한다. 좁히기를 아예 빼는 것도 답은 같고 느려지기만 한다(다시 푼다)
          - 남은 것(고치지 않았다): (가) 난수 조건 아래의 견주기(`en -> a[i] > a[i-1]`)는 세지 않는다. 조건이 굳은 뒤에 그래프를 다시 만들면 될 것이다(추정). 범위가 빠듯하면(`inside {[0:N]}`에 N개, 방향이 난수) 300개에 호출당 1초다(전과 같다. 미루지 않아도 같다). (나) 폭을 늘리거나 자른 값의 견주기(shortint 사슬과 int 한계), 부호가 다른 견주기, 64비트보다 넓은 원소는 세지 않는다. (다) 굳지 않은 마디는 형의 끝으로만 본다(그 마디의 전파 범위는 쓰지 않는다): `a[i] != a[i-1] + 1`처럼 다른 제약이 자리를 더 먹으면 막다른 값이 나와 다시 푼다. (라) 덧셈이 든 사슬(`a[i] >= a[i-1] + K`)은 세션 28의 (나) 그대로다
        - 세션 23에 해 보고 버린 것: 지난 답에서 시작해 달라진 변수 둘레만 푸는 풀이(HANDOFF.md "실패한 접근")
      - [x] 1d-5c 호출 사이에 펼친 논리식 다시 쓰기 (세션 21. 풀이기가 받은 변수·절·link의 순서를 기록해 두고(`Sat::Tape`, `Sat::begin/commit`, cons.cpp `Memo`) 다음 호출의 순서가 끝까지 같으면 떠 둔 풀이기 상태를 되살린다. 호출당: 사슬 1000개 0.21 → 0.18초, 3000개 1.12 → 0.95초. 결과는 기록을 끈 것(`VSIM_CONS_NOMEMO=1`)과 같다. 설계는 DESIGN.md "펼친 논리식 다시 쓰기". tests_agent/cons_memo_basic/state/size/objs/mix/many.sv)
        - 남은 것(고치지 않았다): (1) 되살리는 호출도 식을 돌고 게이트 해시를 찾고 변수를 만든다(사슬 1000개에서 호출의 15~20%쯤: 끈 것의 펴는 시간 0.065초 가운데 0.03초가 줄었다). 이것까지 없애려면 식을 돌지 않고도 "지난번과 같다"를 알아야 한다(읽은 상태 값과 자리의 목록을 견주는 방법). (2) 앞부분만 같은 기록은 다시 쓰지 못한다(마지막 제약의 상수만 바뀌어도 앞을 모두 실제로 넣는다). 중간 상태를 떠 두면 된다. (3) 기록이 메모리를 쓴다(사슬 3000개에서 67MB)
        - 세션 21에 테스트를 쓰다 본 느린 모양(1d-5c와 무관, 고치지 않았다): `a[a.size() - 1] == v`는 크기를 난수로 만들어 인덱스가 난수 인덱스가 된다(원소 1000개 사슬에서 호출당 2초. 크기를 제약하지 않는 배열의 `size()`는 상태로 봐도 된다). 풀 수 없다는 증명이 비둘기집 꼴이면 30초를 넘긴다(`a[i] > a[i-1]`, `base <= a[i] < base + 500`에 원소 501개, base가 난수). 덧셈이 낀 사슬(`a[i] >= a[i-1] + K`)은 비교만 있는 사슬보다 서너 배 느리다
    - [ ] 1d-6 1c의 남은 구석(위 목록)
      - 세션 16(코드 정리)에서 코드를 읽다 본 것. 실행해 확인하지 않았고 고치지도 않았다: (1) `noOutArgs`는 `consExpr`와 dist의 대상에만 걸린다. dist의 가중치·범위 끝(`di.wt`, `di.lo`, `di.hi`), `solve ... before`와 `disable soft`의 피연산자는 `E->bind`만 거쳐서 output·inout·ref 인자의 함수가 거부되지 않을 수 있다(18.5.12). (2) 식을 도는 함수마다 내려가는 자식이 다르다: `randcIn`은 메서드의 `with` 절과 Agg의 aux를 보지 않고, `noOutArgs`와 `inner`는 Agg의 aux를 보지 않는다(`hasRand`와 `argVars`는 둘 다 본다). soft·dist·solve 피연산자의 `with (…)` 안에 든 randc 변수가 `noRandc`를 빠져나가거나, aux로만 닿는 난수 인자 호출이 미뤄지지 않고 unsupported로 나올 수 있다. (3) `solveCons`에서 인자 변수를 정하는 `sample(false, &now)`가 실패해도 `tried` 절과 `held` 블록을 지난 뒤에야 실패로 간다. 해는 없어 보이지만 의도한 흐름인지 확인한다.
      - 세션 26(코드 정리, 세션 17~25의 변경분. 동작 변화 없음): 도우미로 모은 것 `rnd01`, `constv`, `prune`, `mix`, `ivOf`/`fullOf`/`bigScope`, `Sat::copyState`, 퍼저의 `must`. 없앤 것: `Sat::rec`(늘 `!cmp`), `CS::pbase`/`noRec`/`greedy`(멤버로 넘기던 인자를 `fold`, `tryTop`의 인자로), `SumRec::terms`(rterms와 같은 복사본), `CS::sext`(value.h의 것과 같다), `reduce`의 `Fin`. 작은 합(항이 `PrepMin` 미만)은 마디의 `full`, `cin`을 두지 않는다. 버그는 찾지 못했다. 읽다 본 약한 곳(지금은 문제없다, 고치지 않았다): (1) `Sat::first`를 `top` 뒤에 부르면 부호 비트 표시(neg의 2)가 지워진다(주석의 "first 뒤에 부른다"만이 막는다). (2) `nodeFirst`의 `scopes[...]`는 없는 묶음에 빈 항목을 만든다(`sample`의 순회가 끝난 뒤라 영향 없음). (3) `walk`는 `lo`만 보고 `*hi`를 읽는다(부르는 곳이 둘을 함께 준다). 하지 않은 정리: `openBit`을 Vec로 받게 해 `nodePick`과 합치기(`SolveArr::sz`의 `w`와 비트 수가 같은지 확인이 필요), `rleaf`의 겹친 항목 빼기, `shuffle`의 0/1/2와 결정 순서의 띠(1e9, 2e9, 1e12)에 이름 붙이기, `svars`/`nvars`의 deque, `focus`와 `openLit`의 같은 트리 순회 합치기, `first`/`hint`/`prio` 합치기.
      - 세션 30(코드 정리, 세션 27~29의 변경분. 동작 변화 없음): cons.cpp만 고쳤다. `addv1`을 `addv`에 합침(부르는 곳이 하나), `withEach`가 배열을 모를 때의 "묶지 않고 한 번"을 스스로 한다(부르는 세 곳의 같은 뒤처리를 없앰), `sample`의 `nf`와 `lazy`에 두 번 쓴 조건을 `plain`으로, `orderGraph`의 "견주기의 정해진 결과"를 `fixedOf` 하나로, `solveCons`의 다시 풀기(r == 3, 4)의 같은 뒷부분을 하나로, `tighten` 앞의 겹친 확인을 뺌, `orderGraph`는 확인을 미룰 만큼 큰 묶음(`LazyMin`)이 있을 때만 만든다(작은 호출의 헛일). `tools/fuzz_all.sh`의 머리말을 실제와 맞춤(차례로 돌린다, 시뮬레이터 출력의 마지막 줄). 검증: 채점 점수 그대로, tests_agent 245개의 출력과 `tools/fuzz_all.sh` 68줄이 보통 빌드와 `-DCONS_LAZY_MIN=0 -DSAT_TAPE_MIN=0` 빌드 모두 정리 전과 글자까지 같다. 두고 온 것: `fuzz_all.sh`를 코어 수만큼 동시에 돌리기(7분 → 2분쯤. 아래 버그의 동작이 달라져 이번에는 하지 않았다), `agrees`/`passes`/`tryTop`의 비트 훑기를 하나로(`Sat::fits`가 부르는 `diverge()`의 때가 달라질 수 있다), 부호 치우침 `sg ? 1 << (w-1) : 0` 네 곳의 도우미, 묶음마다의 상태(`scopes`, `members`, `whole`, `hardScope`, `stale`, `virgin`)를 구조체 하나로(크다). **찾았지만 고치지 않은 버그**: `tools/fuzz_all.sh`의 `run`은 `fuzz_cons.py`가 실패하면 시뮬레이터를 돌리지 않고 지난 실행의 `r`을 다시 찍는다(생성 실패가 `fails=0 warn=0`으로 보인다. `run` 첫머리에서 `r`을 비우면 된다). → 세션 30 뒤에 지휘 세션이 고쳤다: `run`이 `r`을 "생성 실패"로 두고 시작해, 생성에 실패한 줄은 `fails=0`으로 찍히지 않는다.
      - [x] 세션 27(버그 수정): 객체 배열의 `o.sum() with (int'(item.v)) == t`가 첫 randomize()에서 실패하던 것. 원인: `CS::hasRand`가 메서드의 with 식을 원소에 묶지 않고 봐서 `item`이 지난 호출에 남은 값(그 클래스의 첫 호출이면 null, 아니면 지난번의 마지막 원소)이었다. null이면 난수가 없다고 보고 식 전체를 상태로 계산했고(합 0), 지난 원소가 상태(rand_mode 끔)면 다른 객체의 호출도 틀렸다. `argVars`(함수 인자의 변수 모으기)도 같은 식이라 with 절 안의 함수 호출은 첫 호출에 실패하고 그 뒤에는 "지원하지 않는다"며 제약을 무시했다. 고친 것: with 식을 원소마다 묶어 보는 `CS::withEach`(`Bind`, `eachEl`은 `reduce`와 함께 쓴다)를 `hasRand`, `argVars`, `inner`가 쓰고, `argVars`는 item에서 시작한 자리(`item.v`)의 변수를 `places`로 모은다. 난수가 없는 배열은 `hasRand`가 원소를 다 돌지만 기존 테스트의 시간은 같다(cons_node_big 7.2 → 7.1초, cons_node_mix 5.3 → 5.5초). tests_agent/cons_osum_basic/edge/mix/state/fn/fail.sv(고치기 전 빌드는 여섯 모두 걸린다). 변이 넷 가운데 셋을 잡는다(첫 원소만 보기: edge, state, fn. `argVars`의 묶기 빼기와 item 자리 모으기 빼기: fn). `inner`의 묶기를 뺀 변이는 답이 달라지지 않는다(안쪽 호출을 못 찾으면 바깥 호출의 인자로 한꺼번에 정해진다). 남은 것: 제약 안에서 null 원소의 속성을 읽으면(`item.v`, `o[1].v` 모두) 실패가 아니라 `null object access`로 멈춘다(전부터 같다). 1비트 조건이 낀 `on -> 합 == 400; !on -> 합 == 9`는 12번 모두 한쪽만 나왔다(답은 맞다. 분포는 보지 않았다).
    - 큰 배열의 속도(세션 12 실측, 호출당. 세션 19의 값은 위 1d-5a): 원소 1000개에 `a[i] < 1000`과 `a[i] >= a[i-1]` 0.8초(여기에 `a[idx] > 10`을 더하면 3.5초), 바이트 64~256개의 `sum() with (int'(item)) == 100` 2.4초, 8비트 64개의 `unique` 0.2초, 원소 100개는 0.06초. 변수마다 SAT를 여러 번 부르고 한 번이 묶음 전체에 비례하는 것이 원인이다(원소 수의 제곱)
    - 크기와 원소를 함께 건 제약은 크기를 먼저 정하고 실패하면 다른 크기로 다시 한다(16번까지). 크기의 가짓수가 그보다 많고 풀리는 크기가 드물면 실패한다. 크기를 원소와 함께 푸는 방법은 아직 없다
    - 줄어든 배열에서 빠진 객체도 pre/post_randomize가 불리고 그 제약이 풀이에 들어간다(크기를 정하기 전에 객체 목록을 만든다)
- [ ] M5-3 clocking, `##` 지연
- [ ] M5-4 SVA: sampled 함수, sequence, property, sequence event (16장, 9.4.2.4)
- [ ] M5-5 covergroup (19장)
- [ ] M6 UVM 구동 (ext/uvm-core, UVM_NO_DPI)
- [ ] M7 성능: Icarus 대비 실측, 병목 개선 (Verilator는 2-state 속도 참고용)
- [x] 연관 배열의 인덱스 변환(세션 17): 좁은 부호 없는 인덱스가 부호 확장되던 것. `mkKey`가 값의 폭 대신 키 형의 폭으로 본다(tests_agent/assoc_key_conv.sv)
