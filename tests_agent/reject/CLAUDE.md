# tests_agent/reject/ 파일별 역할

컴파일 오류로 거부해야 하는 소스. `./verify.sh`는 파일마다 vsim이 `error:`를 내고 0이 아닌 코드로 끝나는지만 본다(기대 출력 없음).
첫 줄이 `// args:`이면 그 옵션으로 돌린다. 파일을 더하거나 지우면 이 목록도 고친다.

## 문법, 속성, 식
- `attr_not_const.v`: 속성 값은 상수여야 한다(5.12).
- `attr_unterminated.v`: 닫히지 않은 속성.
- `directive_inside.v`: 모듈 안의 `` `default_nettype ``(22.8).
- `tilde_or.v`: `~`와 `|`를 띄어 쓴 식.
- `zero_repl.v`: 0번 복제는 연결 안에서만 쓴다(11.4.12.1).
- `stream_wide.v`: 대상보다 넓은 stream(11.4.14.3).
- `string_to_logic.v`: 문자열은 byte 배열에만 넣는다(5.9).
- `nested_generate.v`: generate 영역은 겹칠 수 없다(27.3).
- `genvar_reuse.v`: 겹친 generate 반복은 genvar를 함께 쓸 수 없다.

## SystemVerilog 전(-g2005)에는 안 되는 것, 표준 판의 차이
- `for_no_init.v`: for의 초기화 생략(1800-2012부터).
- `func_no_args.v`: 함수에는 입력이 있어야 한다.
- `init_not_const.v`: 변수 초기값은 상수여야 한다.
- `input_data_type.v`: `input reg`.
- `reg_driven.v`: reg를 output 포트에 연결.
- `unnamed_block_decl.v`: 이름 없는 블록의 선언.
- `soft_union.v`: soft union(1800-2023부터).

## 선언, 이름, parameter, 타입
- `used_before.v`: 선언 전에 쓴 이름(6.21).
- `import_late.v`: import로 쓴 이름을 나중에 선언(26.3).
- `fwd_typedef.v`: 끝내 정의되지 않은 forward typedef(6.18).
- `hier_type.v`: 타입은 계층 이름으로 부를 수 없다(6.18).
- `func_same_name.v`: 함수 이름과 같은 지역 변수(13.4.1).
- `gate_shadow.v`: 게이트 인스턴스 이름이 바깥 범위의 변수를 가린다.
- `child_param.v`: 아래 인스턴스의 parameter로 상수식을 만들 수 없다.
- `defparam_local.v`: parameter 포트 목록이 있으면 본문의 parameter는 localparam이다(6.20.1).
- `defparam_missing.v`: 없는 parameter에 defparam.
- `param_no_value.v`: 포트 목록 밖의 parameter는 값이 필요하다.
- `specparam_in_param.v`: specparam을 parameter에 쓸 수 없다(6.20.5).
- `type_restrict.v`: `parameter type enum` 제한에 맞지 않는 타입(6.20.3).
- `type_case_value.v`: 타입은 타입하고만 비교한다(6.23).
- `enum_int.v`: 캐스트 없는 enum 대입(6.19.3).
- `const_write.v`: const 변수에 쓰기(6.20.6).
- `pattern_default.v`: 크기를 모르는 배열의 대입 패턴 default(10.9.1).

## net, 게이트, 포트, 대입
- `gate_delays.v`: buf의 지연은 두 개까지.
- `gate_empty.v`: 게이트 단자는 비울 수 없다.
- `udp_row.v`: UDP 표의 입력 수가 포트 수와 다르다.
- `inout_default.v`: inout 포트에는 기본값이 없다(23.2.2.4).
- `port_twice.v`: 명시적 포트 이름의 중복.
- `star_twice.v`: `.*`를 두 번 쓴 포트 연결(23.3.2.4).
- `mixed_drive.v`: 변수는 연속 대입과 절차적 대입을 함께 받을 수 없다(6.5).
- `two_cont.v`: 변수의 연속 드라이버는 하나뿐이다(6.5).
- `ref_net.v`: net은 ref 인자로 줄 수 없다(13.5.2).
- `nba_auto_event.v`: NBA 이벤트 제어에 자동 변수를 쓸 수 없다.
- `func_calls_get.v`: 함수는 기다리는 task를 부를 수 없다(13.4.4).
- `modport_write.v`: modport의 입력에 쓰기(25.5).
- `vif_assign.v`: virtual interface는 연속 대입에 쓸 수 없다(25.9).
- `vif_case_eq.v`: virtual interface에는 `==`와 `!=`만 있다(25.9).

## 클래스와 내장 클래스
- `abstract_new.v`: virtual class의 객체 생성(8.21).
- `pure_missing.v`: 구현하지 않은 pure virtual(8.21).
- `override_type.v`: 반환 타입이 다른 재정의(8.20).
- `extern_proto.v`: 원형과 다른 클래스 밖 정의(8.24).
- `class_unadorned.v`: 매개변수가 있는 클래스를 밖에서 이름만으로 쓸 수 없다(8.25.1).
- `iface_method_conflict.v`: 서로 다른 특수화에서 온 메서드의 충돌(8.26.6.3).
- `iface_type_conflict.v`: 두 interface class에서 온 같은 이름의 타입(8.26.6.2).
- `local_access.v`: 클래스 밖에서 local 멤버 쓰기(8.18).
- `cprop_local.v`: 매개변수 클래스의 local 속성을 밖에서 쓰기(8.18).
- `cprop_missing.v`: 형 매개변수로 고른 기반 클래스에 없는 속성을 밖에서 쓰기(8.25).
- `local_new.v`: local 생성자는 파생 클래스에서도 부를 수 없다(8.18).
- `static_this.v`: static 메서드에서 비정적 멤버 쓰기(8.10).
- `mailbox_type.v`: 형을 정한 mailbox에 다른 타입 넣기(15.4.9).
- `process_new.v`: process는 new로 만들 수 없다(9.7).

## union과 패턴
- `tagged_assign.v`: tagged union에는 정수를 바로 대입할 수 없다(7.3.2).
- `tagged_member.v`: tagged 식의 멤버 이름은 그 union에 있어야 한다(11.9).
- `tagged_no_value.v`: void가 아닌 멤버에는 값이 있어야 한다(11.9).
- `tagged_void_value.v`: void 멤버에는 값을 줄 수 없다(11.9).
- `tagged_plain.v`: tagged가 아닌 union에는 tagged 식을 쓸 수 없다(11.9).
- `void_member.v`: void 멤버는 tagged union에서만 된다(7.3.2).
- `pattern_scope.v`: 패턴 변수는 else에서 보이지 않는다(12.6.2).
- `pattern_twice.v`: 패턴 변수 이름은 한 패턴 안에서 하나뿐이다(12.6).

## 난수화 (18장)
- `rand_real.v`: 정수형, 배열, unpacked 구조체, 객체 핸들만 rand로 선언할 수 있다(18.4).
- `rand_packed_member.v`: packed 구조체의 멤버에는 rand를 붙일 수 없다(18.4).
- `randc_handle.v`: 객체 핸들은 randc로 선언할 수 없다(18.4).
- `randc_struct.v`: unpacked 구조체는 randc로 선언할 수 없다(18.4).
- `pre_randomize_task.v`: `pre_randomize()`는 인자 없는 함수다(18.6.2).
- `randomize_override.v`: `randomize()`는 재정의할 수 없다(18.6.3).
- `randomize_arg_expr.v`, `randomize_arg_unknown.v`: `randomize()`의 인자는 그 객체의 속성 이름이어야 한다(18.11). 식을 준 경우와 없는 이름을 준 경우.
- `rand_mode_func_array.v`: 함수로 쓴 `rand_mode()`는 원소 하나를 골라야 한다(18.8).
- `rand_mode_not_rand.v`: rand가 아닌 변수에는 `rand_mode()`를 쓸 수 없다(18.8).
- `rand_mode_override.v`: `rand_mode()`는 재정의할 수 없다(18.8).
- `constraint_mode_override.v`: `constraint_mode()`는 재정의할 수 없다(18.9).
- `std_randomize_net.v`: `std::randomize()`의 인자는 변수여야 한다(18.12).
- `std_randomize_real.v`: `std::randomize()`는 정수형 변수만 받는다(18.12).

## 제약 (18.5, 18.7)
- `cons_undeclared.v`: 제약 블록의 없는 이름(18.5).
- `cons_case_eq.v`: 제약에는 `===`, `!==`를 쓸 수 없다(18.3).
- `cons_with_case_eq.v`: `randomize() with`의 제약에도 `===`, `!==`를 쓸 수 없다(18.3).
- `cons_local_scope.v`: `local::`은 `randomize() with`의 제약 블록에서만 쓴다(18.7.1).
- `cons_with_restricted.v`: `with (이름 목록)`이 있으면 목록에 든 이름만 클래스에서 찾는다(18.7).
- `cons_foreach_dims.v`: foreach의 반복 변수가 배열의 차원보다 많다(18.5.8.1).
- `cons_foreach_scalar.v`: foreach의 대상이 배열이 아니다(18.5.8.1).
- `cons_unique_type.v`: unique의 구성원은 정수형 변수나 그 배열이다(18.5.5).
- `cons_unique_randc.v`: randc 변수는 unique에 쓸 수 없다(18.5.5).
- `cons_solve_randc.v`: randc 변수는 `solve ... before`에 쓸 수 없다(18.5.10).
- `cons_soft_randc.v`: randc 변수에는 soft 제약을 걸 수 없다(18.5.14).
- `cons_dist_randc.v`: randc 변수에는 dist를 쓸 수 없다(18.5.4).
- `cons_func_output.v`: 제약에 쓰는 함수는 output, inout, ref 인자를 가질 수 없다(18.5.12).
- `extern_constraint_missing.v`: extern으로 선언한 제약의 정의가 없다(18.5.1).
- `pure_constraint_missing.v`: 물려받은 pure constraint를 정의하지 않았다(18.5.2).
- `pure_constraint_nonvirtual.v`: pure constraint는 virtual class에만 둘 수 있다(18.5.2).

## randsequence (18.17)
- `randseq_args.v`: 생성 규칙의 인수 개수가 맞지 않다(18.17.7).
- `randseq_return.v`: 값을 돌려주지 않는 생성 규칙의 return 값(18.17.6).
- `randseq_twice.v`: 생성 규칙 이름의 중복.
- `randseq_undef.v`: 정의되지 않은 생성 규칙.

## specify, 타이밍 체크 (30장, 31장), 커버리지
- `path_width.v`: 병렬 연결(`=>`) 경로의 양쪽 폭이 다르다.
- `coverage_args.v`: `$coverage_control`의 인수가 모자란다(40.3.2).
- `tcheck_name.v`: 모르는 타이밍 체크 이름.
- `tcheck_args.v`: 인수가 모자란다(31.3).
- `tcheck_hier.v`: 단자는 이 모듈의 신호여야 한다.
- `tcheck_edge.v`: 에지 기술자가 아니다(31.5).
- `tcheck_no_edge.v`: `$width`의 기준은 에지가 있어야 한다(31.4.4).
- `tcheck_nochange.v`: `$nochange`의 기준은 posedge나 negedge다(31.4.6).
- `tcheck_threshold.v`: notifier 앞에 threshold가 있어야 한다(31.4.4).
- `tcheck_limit_var.v`: 한계는 상수여야 한다.
- `tcheck_neg_limit.v`: 음수 한계는 `$setuphold`, `$recrem`에만 쓴다(31.9).
- `tcheck_cond.v`: 조건에서 신호를 합칠 수 없다(31.7).
- `tcheck_cond_x.v`: 조건은 1비트 0이나 1과 비교한다(31.7).
- `tcheck_notifier.v`: notifier는 변수여야 한다(31.6).
- `tcheck_notifier_wide.v`: notifier는 1비트여야 한다(31.6).
- `tcheck_delayed_src.v`: 지연 신호 하나에 원본이 둘이다(31.9).
- `tcheck_delayed_var.v`: 지연 신호는 net이어야 한다(31.9).
- `tcheck_delayed_width.v`: 지연 신호의 폭이 원본과 다르다(31.9).
