# TASKS

형식: `- [ ]` 할 일, `- [x]` 끝. 괄호 안은 관련 ivtest 이름. M2의 분류는 테스트 원본과 Icarus 출력 차이를 보고 한 것이라, 디버깅으로 확정한 원인은 아니다.

## 끝난 것
- [x] M0 계획, 채점기, 저장소 규칙
- [x] M1 전처리기, lexer, parser
- [x] M2 elaboration, 식·문장 코드 생성, 스케줄러, net·gate·UDP, system task, VCD, 첫 채점 1550/1776

## M2 Verilog-2005 (진행 중)
실행 순서
- [x] 시각 0 순서를 docs/DESIGN.md 규칙대로 (pr1956211 br_ml20190806a pr243 pr590 pr596 pr693 pr812 pr985 pr1002a pr2043585 pic)
- [x] `@*`에서 begin-end 블록이나 for 문이 스스로 쓰는 변수는 감시 목록에서 빼기 (br1000)
- [x] 단순 alias 연속 대입은 큐를 거치지 않고 바로 전파
- [x] 함수 안의 `disable 블록`이 무한 반복 (constfunc9 constfunc10 disblock2)
- [x] static 함수의 중첩 호출: 인자를 모두 계산한 뒤 slot에 저장 (fr47)

이름과 선언
- [x] 기본 timescale 1s/1s (br_gh156 pr1403406 resetall)
- [ ] 선언 중인 이름은 자기 범위식에서 숨기기: `input [w-1:0] w` (br961)
- [ ] `task이름.변수` 계층 참조 (ldelay1 ldelay3 pr1988310 pr307a scope5)
- [ ] 이름 있는 블록·task 안의 parameter와 그 defparam (scoped_events)
- [ ] generate 블록 안에서 자기 블록 이름으로 시작하는 defparam (pr3557493)
- [ ] 인스턴스 이름이 붙은 generate loop의 상위 신호 참조 (pr3409749: `top.pass`)
- [ ] 포트 목록 없는 모듈의 `output reg a` 허용 (module_output_port_var2), 폭이 다른 net 재선언은 경고 (pr1723367)
- [ ] pullup/pulldown 단자 여러 개 (pr1787423 pr1787423b pr2834340 pr2834340b), UDP 이름 연결에서 빠진 포트 (udp_dff)
- [ ] procedural assign/deassign의 비트·부분 선택 (assign3.2E assign_deassign_pv)
- [ ] `inout` 양쪽이 같은 net인 모듈 `id(a,a)` (inout br_gh1178b br_gh1178c)
- [ ] `$countdrivers` (countdrivers1~5), `$dumpvars`의 배열 원소 인자와 중복 처리 (array_word_check dump_memword vcd-dup)
- [ ] force 대상이 범위 밖 상수 인덱스일 때 crash (array_lval_select4a)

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
- [ ] `<= @(event)`의 대상이 연결식이거나 이벤트가 여럿일 때 (nb_ec_concat nb_ec_multi_ev pv_wr_vec4_nb_ec pv_wr_vec4a_nb_ec)
- [ ] 변수 지연 `wire #(p/3)` (delay5 delay_var real_delay), 게이트의 시각 0 지연 (br960a~d)
- [ ] specify 경로 지연, `$sdf_annotate`, tchk 무시 (sdf* sdf_del_* specify* specify_01 br1006 br_gh315 br_gh316* br_gh356* pr1877743 pr2829776b pr3499807 pr1587669 pr2972866)
- [ ] x 제어일 때 스위치 강도 표시 StL/StX (cmos switch_primitives pr1787394a pr1787394b), tran에 force (pr2937417b/c), tranif 지연 (pr2941939)

system task
- [ ] `$itor`·실수 지연 반올림 (itor_rtoi br1029a br1029b), `%G` `%E` 대문자 (pr1699519), `$ferror`의 닫힌 fd (pr2800985a)
- [ ] `$fread` `$readmem` `$writemem` 인자 오류 경고 문구 (fread readmem-error writemem-error), `reg mem[N:0]`의 읽기 방향 (mem1)
- [ ] `$fscanf %u %z` (fscanf_u fscanf_z), `$q_*` 통계의 x 값 (queue_stat), `%s` 폭 (string13 string14)

거부해야 할 코드 (NOERR 63개)
- [ ] `-g2005`에서 SV 전용 문법 거부 (br1015a br1027* br_gh25* br_gh1268a event_array module_inout_port_type parameter_no_default unnamed_*_var_decl)
- [ ] 포트·변수 중복 선언과 폭 불일치 (module_nonansi_* task_nonansi_* task_port_range_mismatch pr1704013)
- [ ] generate 안의 specify·parameter·genvar 재사용, 중첩 generate (generate_spec* parameter_in_generate1 br_gh533 br_gh1117 spar_*)
- [ ] 없는 parameter나 지역 parameter에 defparam (parameter_override_invalid2/6 pr498b), 상수가 아닌 초기값 (check_constant_3/4)
- [ ] 그 밖: automatic_error3 br_gh1175* br_gh956a function4 module_in*_port_list_def no_timescale_in_module par_mismatch pr1520314 pr1763333 pr2792883 pr2794144 repl_zero_wid_fail scope2b specparam2 udp_delay_fail

원인 미확인
- [ ] always3.1.6D port-test5 port-test6 pr1581580 pr1701855b pr1752353 pr2121536 pr2121536b pr2728812a pr2815398a pr2815398a_std resolv1 scanf2 signed_a br_gh127c/d/f br_gh1497a/b br_gh889 br_ml20190814 pr1026 pr1823732 pr1861212a pr3194155 pr938b urand_r urand_r2 urand_r3

- [ ] 고친 기능마다 tests_agent/에 작은 테스트 추가, `./verify.sh`로 채점

## 이후 단계
- [ ] M3 SV 설계 기능: struct, enum, package, interface, 배열 (ivtest sv 목록)
- [ ] M4 SV 검증 기능: class, queue, 연관 배열, mailbox, process, virtual interface (sv-tests 7, 8, 9, 15장)
- [ ] M5 randomize/constraint, covergroup, clocking, SVA (sv-tests 14, 16, 18, 19장)
- [ ] M6 UVM 구동 (ext/uvm-core, UVM_NO_DPI)
- [ ] M7 성능: Icarus 대비 실측, 병목 개선 (Verilator는 2-state 속도 참고용)
