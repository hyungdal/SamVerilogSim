# tests_agent/ 파일별 역할

에이전트가 더한 회귀 테스트. `./verify.sh`가 채점한다(사용자 소유인 `tests/`와 따로 둔다).

- `이름.v`, `이름.sv`: 테스트 하나. 첫 줄이 `// args:`로 시작하면 그 옵션을 준다.
- `이름.exp`: 기대 출력. 있으면 이것과 비교하고, 없으면 Icarus Verilog의 출력과 비교한다. Icarus가 지원하지 않거나 일부러 다르게 한 동작에 둔다. 아래에서 **[exp]**로 표시했다.
- `*.sdf`: 테스트가 `$sdf_annotate`로 읽는 SDF 파일.
- `reject/`: 컴파일 오류로 거부해야 하는 소스. 목록은 `reject/CLAUDE.md`.

테스트를 더하거나 지우면 이 목록도 고친다. 테스트를 약하게 만들지 않는다.

## 식, 선언, 이름
- `const_context.v`: 상수식의 문맥 부호와 폭, x가 든 범위 선택.
- `expr_selfdet.v`: 자기 결정 문맥, 거듭제곱 부호, 범위 밖 비트 선택, case 폭 맞춤, 0번 반복, 파라미터 문자열.
- `hier_names.v`: task 안 변수, 이름 있는 블록의 parameter, generate 안 defparam, 상위 모듈 이름, 암시적 net.
- `implicit_net_order.v`: 암시적 net은 가장 먼저 쓰인 자리에서 선언된다(6.10).
- `decl_order.sv` [exp]: 이름은 선언된 뒤에만 보인다(6.21, 26.3).
- `sv_scopes.sv` [exp]: 중첩 모듈, package export, 상수 함수의 static 변수, foreach 생략, 이름 붙은 반복문, soft union, enum 범위.
- `type_match.sv` [exp]: 형 비교(6.23), 배열 slice 대입, `$ungetc`, 코드 커버리지 함수, interface class의 이름 충돌.
- `array_index.sv` [exp]: 고정 배열의 `item.index`(7.12.4), 복합 대입의 대상은 한 번만 정한다(11.4.1).
- `compound_once.sv` [exp]: 복합 대입의 왼쪽 첨자는 한 번만 계산한다. 2-state 대상의 x, z.
- `tagged_union.sv` [exp]: union, tagged union, 패턴 매칭(7.3, 11.9, 12.6).

## 스케줄링과 시각 0
- `finish_slot.v`: `$finish`를 부른 시각의 `$strobe`, `$monitor`, 다른 스레드의 처리.
- `nba_event.v`: `a <= [repeat(n)] @(이벤트) b`.
- `sens_disable.v`: `@*` 감시 목록, 함수 안의 disable, static 함수의 중첩 호출.
- `t0_const_event.v`: 시각 0에 상수 net의 변화가 내는 이벤트와 always의 대기 순서.
- `t0_propagate.v`: 연속 대입의 여러 식 모양이 값 변화를 전파하는 시점.
- `t0_thread_order.v`: 시각 0의 initial 실행 순서(계층, generate, 인스턴스 배열).

## net, 강도, 포트
- `net_delay.v`: net 선언 대입의 지연, 변수 지연, 게이트의 상승/하강 지연, 짧은 펄스 제거.
- `net_delay_decl.v` [exp]: net 선언의 지연은 연속 대입의 지연에 더해진다(28.16).
- `strength.v`: 스위치와 다중 드라이버의 강도.
- `resistive.v` [exp]: 저항성 소자의 강도 감소(28.13).
- `tran_delay.v`: tranif 지연과 처음의 x, 분리된 포트를 지나가는 force.
- `port_width.v`: 폭이 다른 포트 연결, 안에서 구동하는 input.
- `port_concat.v` [exp]: 이어 붙인 포트의 방향별 연결(23.2.2.1), `$fclose`와 `$fmonitor`.
- `port_stream_ic.sv` [exp]: `-ginterconnect`에서도 스트리밍 포트 연결의 순서가 유지된다.

## 경로 지연과 SDF (`-gspecify`)
- `port_path.v`: 모듈 경로 지연. 전체·병렬 연결, 상승/하강/z 지연, 조건, 에지.
- `sdf_annotate.v` + `sdf_slash.sdf`: `$sdf_annotate`로 IOPATH 지연을 바꾼다(DIVIDER `/`).
- `sdf_forms.v` [exp] + `sdf_dot.sdf`: DIVIDER, COND, CONDELSE, INCREMENT, 와일드카드 INSTANCE.
- `sdf_cond.v` [exp] + `sdf_cond.sdf`, `sdf_syntax.sdf`, `sdf_cut.sdf`: COND는 같은 조건의 경로에만 적용한다(32.4.1). 문법 오류와 중간에 잘린 파일의 처리.
- `sdf_interconnect.v` [exp] + `sdf_interconnect.sdf`: INTERCONNECT와 PORT(32.4.4).
- `sdf_interconnect_off.v` [exp] + `sdf_interconnect_off.sdf`: `-ginterconnect`가 없으면 경고하고 쓰지 않는다.
- `sdf_tcheck.v` [exp] + `sdf_tcheck.sdf`: SDF의 TIMINGCHECK가 한계를 바꾼다(32.4).
- `sdf_tcheck_late.v` [exp] + `sdf_tcheck_late0.sdf`, `sdf_tcheck_late1.sdf`, `sdf_tcheck_late2.sdf`, `sdf_tcheck_bad.sdf`: 값이 전달되는 중에 SDF로 지연을 바꾼다. 단위 변환의 반올림과 잘못된 항목.

## 타이밍 체크 (31장)
- `tcheck_basic.v` [exp]: 두 신호 체크의 경계, 조건, 에지 목록, 벡터, notifier.
- `tcheck_skew.v` [exp]: `$skew`, `$timeskew`, `$fullskew`, `$nochange`.
- `tcheck_delayed.v` [exp]: 음수 한계와 지연 신호(31.9).
- `tcheck_delayed_off.v` [exp]: `-gspecify`가 없을 때의 지연 신호.

## system task
- `file_errors.v`: 잘못된 파일 번호, `$ferror`, 읽기 부족, 메모리 파일 인자.
- `scan_forms.v`: `$sscanf`의 자릿수 규칙과 실수, 시간 형식.

## 클래스와 내장 클래스
- `class_basic.sv` [exp]: 상속, 가상 메서드, interface class, static, 얕은 복사(8장).
- `class_param.sv` [exp]: 매개변수 클래스의 특수화(8.25), 클래스 밖 정의(8.24).
- `cprop_basic.sv` [exp]: 매개변수 클래스의 속성을 클래스 밖에서 읽고 쓰기의 기본 동작. 메서드를 부르기 전에 밖에서 먼저 건드려도 선언된 자리의 속성인지(기본값 읽기, 마지막 속성 쓰기, 특수화 둘, 폭과 배열 크기가 매개변수에 달린 속성).
- `cprop_edge.sv` [exp]: 같은 접근의 경계. 속성이 하나뿐이거나 20개인 클래스의 첫·가운데·마지막 속성, 형 매개변수, 정적 속성 사이에 낀 속성, 크기가 변하는 속성(문자열, 큐, 동적 배열, 연관 배열).
- `cprop_inherit.sv` [exp]: 상속과의 조합. 매개변수 클래스를 물려받은 클래스(보통·매개변수), 형 매개변수로 고른 기반, 기반 핸들로 본 속성, 같은 이름으로 가린 속성.
- `cprop_state.sv` [exp]: 호출 사이에 상태가 바뀌는 경우. 밖에서 쓴 값과 메서드가 바꾼 값을 번갈아 보기, 복합 대입, 객체 둘과 핸들 바꾸기, 얕은 복사, 핸들 배열과 큐, 논블로킹 대입.
- `cprop_mix.sv` [exp]: 다른 기능과의 조합. 담긴 객체의 사슬, 구조체 멤버와 비트 선택, ref·output 인자, `randomize() with`와 rand_mode, 모듈 parameter로 만든 특수화, 속성을 기다리는 wait와 이벤트 속성.
- `vif_class.sv` [exp]: virtual interface를 클래스와 task에서 쓰기(25.9).
- `std_classes.sv` [exp]: mailbox, semaphore, process(15.3, 15.4, 9.7).
- `std_classes2.sv` [exp]: 내장 클래스의 상속, 여러 타입의 메시지, 기다린 순서.

## 난수화 (18장)
- `rand_basic.sv` [exp]: `randomize()`의 뼈대. rand/randc 변수의 형, pre/post_randomize, 객체 멤버.
- `rand_mode.sv` [exp]: `rand_mode()`, `constraint_mode()`, `randomize(null)`, `randomize(변수 목록)`.
- `rand_state.sv` [exp]: srandom, get/set_randstate, 객체 안정성.
- `rand_static.sv` [exp]: 정적 rand 변수와 객체 핸들의 큐.
- `rand_width.sv` [exp]: 1비트부터 64비트를 넘는 rand 변수, randc의 순환.
- `randseq.sv` [exp]: randsequence(18.17).

## 제약 풀이기 (18.5, 18.7)
- `cons_basic.sv` [exp]: 식 제약, inside, `->`, 풀 수 없을 때, `randomize() with`, `randomize(null)`.
- `cons_ops.sv` [exp]: 제약 식의 연산자. 푼 뒤 같은 식을 다시 계산해 확인한다.
- `cons_scope.sv` [exp]: 이름 찾기(18.7), 객체 멤버의 제약, 상속, if-else, constraint_mode, rand_mode.
- `cons_state.sv` [exp]: 상태 식(함수 호출, 실수, 문자열, 배열 원소), guard, 4값 난수 변수.
- `cons_foreach.sv` [exp]: foreach와 배열 크기 제약(18.5.8.1).
- `cons_array.sv` [exp]: 난수 변수로 고르는 원소·비트, 배열 축약 메서드(18.5.8.2), unique(18.5.5).
- `cons_size.sv` [exp]: 배열 크기 제약의 구석. 크기와 원소를 함께 보는 제약, 연관 배열, `$size`, 크기 재시도.
- `cons_soft.sv` [exp]: soft 제약의 우선순위(상속, with 절, 담긴 객체), `disable soft`, 조건·foreach 안의 soft, 크기의 soft(18.5.14).
- `cons_dist.sv` [exp]: `dist` 가중치의 빈도(`:=`, `:/`, default, 상태 변수 가중치, 조건 안), `solve ... before`의 빈도, 제약이 걸린 randc의 순환(18.5.4, 18.5.10, 18.4.2).
- `cons_func.sv` [exp]: 난수 인자의 함수 호출(18.5.12). 인자의 변수가 먼저 정해지는 순서(연쇄, 겹친 호출, 메서드, 배열 인자), 함수가 정하는 배열 크기, soft·randc·with 절·`std::randomize`와 함께, 순서 때문에 실패하는 경우, 순환의 경고.
- `cons_pow.sv` [exp]: 난수 지수의 `**`(표 11-4). 지수나 밑을 구하기, 문맥 폭의 넘침, 음수 지수, 0의 음수 제곱(x), 폭보다 큰 지수, 풀 수 없는 경우.
- `cons_inside_sum.sv` [exp]: `inside`의 집합에 든 빈 배열의 축약 메서드(값의 폭이 좁아도 왼쪽의 폭으로 비교한다).
- `cons_big.sv` [exp]: 큰 배열의 제약(원소 600개의 사슬, 한 원소의 두 토막이 서로 다른 사슬, 짝지은 두 배열, 순열뿐인 `unique`, XOR로만 이어진 사슬, 가운데를 상태 값으로 묶은 사슬과 풀 수 없는 경우). 묶음을 다시 나누는 코드(`CS::resplit`)를 본다.
- `cons_big_state.sv` [exp]: 큰 배열의 제약에서 호출 사이에 바뀌는 상태(범위를 정하는 상태 변수, constraint_mode로 사슬 방향 바꾸기, 배열 크기 0~1025, 원소 객체의 rand_mode). 실패하면 값이 그대로인지도 본다.
- `cons_big_cross.sv` [exp]: 나뉜 묶음 사이의 제약(사슬의 양 끝과 가운데, 몇 자리에서만 이어진 두 사슬, 행과 열로 이어진 2차원 배열, 난수 인덱스, 토막의 양 끝 차).
- `cons_big_edge.sv` [exp]: 큰 배열 제약의 경계(해가 하나뿐인 256개 사슬과 해가 없는 257개, 100비트 원소, 부호 있는 원소, 난수 크기의 큐, 원소 0~65개).
- `cons_big_mix.sv` [exp]: 큰 배열의 제약과 soft, dist, solve-before, randc, 난수 인자의 함수 호출, with 절, 담긴 객체의 조합.
- `cons_tree_sum.sv` [exp]: 큰 배열의 `sum()` 제약의 기본 동작(원소 1~300개, 목표 합 여럿, 호출마다 답이 달라지는지, 32비트 원소의 64비트 합). 트리로 더하는 `CS::reduce`와 마디를 먼저 결정하는 순서를 본다. 고치기 전에는 시간 한도를 넘긴다.
- `cons_tree_edge.sv` [exp]: 축약 제약의 경계와 실패(빈 배열, 원소 하나, 해가 하나뿐인 합, 가장 큰 합보다 1 큰 합과 음수 합의 거부와 값 보존, 8비트에서 도는 합, 음수 원소, 합 때문에 정해지는 난수 크기).
- `cons_tree_ops.sv` [exp]: 둘씩 묶어 계산해도 값이 같은지: and·or·xor·sum을 한꺼번에(원소 5, 37, 64개), 16비트에서 도는 product, `item.index`를 쓰는 with, 조건을 세는 합, 연관 배열과 내려가는 범위의 고정 배열.
- `cons_tree_state.sv` [exp]: 큰 합 제약에서 호출 사이에 바뀌는 상태(목표와 크기, 원소의 위쪽 한계, constraint_mode, 객체 배열 원소의 rand_mode와 그것만으로 합을 넘는 경우).
- `cons_tree_mix.sv` [exp]: 큰 합 제약과 다른 기능의 조합(원소마다의 범위, 서로 묶인 두 합, soft, dist와 solve-before, 함의 안의 합, unique, 2차원 배열의 행 합).
- `cons_tree_idx.sv` [exp]: 큰 배열을 가리키는 난수 인덱스(사슬의 한 자리, 될 수 있는 자리가 넷뿐이거나 없는 경우, 인덱스 둘, randc 인덱스, solve-before로 순서가 정해진 인덱스, 꺼 둔 인덱스). 인덱스 변수를 먼저 정하는 순서(`idxVars`)를 본다.
- `cons_add_basic.sv` [exp]: `+`로 길게 이은 덧셈 제약(`CS::plusTerms`, `CS::fold`)의 기본 동작. 항 4, 5, 16, 120개의 합과 배열이 아닌 변수 여섯 개의 합이 제약을 지키고 호출마다 답이 달라지는지. 일렬로 더하던 빌드는 120개에서 시간 안에 끝나지 않는다.
- `cons_add_edge.sv` [exp]: 긴 덧셈의 경계. 항 셋(일렬)과 넷(묶어 더하기), 해가 하나뿐인 합, 해가 없는 합(값이 그대로 남는다), 8비트 문맥과 연결식 안에서 도는 합, 음수 항, 항 사이의 상수와 상태 변수.
- `cons_add_shape.sv` [exp]: 긴 덧셈의 모양. 오른쪽으로 이은 것, 괄호로 둘씩 묶은 것, 뺄셈이 낀 것(뺄셈을 덧셈으로 묶는 변이를 잡는다), 항이 곱·시프트·조건식·함수 호출·나머지인 것(항을 자기 폭으로 펴는 변이를 잡는다), 같은 변수가 여러 항에 나오는 것, 변수를 나눠 쓰는 두 합, 양쪽이 합인 비교.
- `cons_add_state.sv` [exp]: 긴 덧셈과 호출 사이의 상태. 바뀌는 목표와 상태 항, `constraint_mode`, `rand_mode`로 상태가 된 항, x가 든 상태 항(실패하고 값이 남는다. 항의 x를 버리는 변이를 잡는다)과 회복, `randomize(목록)`.
- `cons_add_mix.sv` [exp]: 긴 덧셈과 다른 기능의 조합. foreach 안의 네 원소 창, 함의, soft, dist와 solve-before, unique, `randomize() with`, `std::randomize()`, 합으로 정해지는 큐 크기, 객체 멤버가 항인 경우.
- `cons_add_big.sv` [exp]: 아주 긴 덧셈. 항 128개(합 100, 5000, 가장 큰 합, 0, 풀 수 없는 합)와 256개, 범위 제약이 걸린 16비트 항 200개. 지금 3~4초 걸린다(대부분 합 5000과 16비트 200개). 일렬로 더하던 빌드는 시간 안에 끝나지 않는다.
- `cons_usum_basic.sv` [exp]: `unique`인 배열의 원소를 모두 더한 합(`CS::sortedView`)의 기본 동작. 합이 가장 작은 합에 가까운 7비트 70개와 10비트 50개, 가운데쯤인 8비트 24개, with가 없어 원소의 폭에서 도는 합, 호출마다 답이 달라지는지. 고치기 전 빌드는 시간 안에 끝나지 않는다.
- `cons_usum_edge.sv` [exp]: unique와 합의 경계. 원소 셋(정렬된 쪽을 쓰지 않는다)과 넷, 가장 작은 합과 큰 합(해가 한 묶음뿐), 그보다 1 작거나 큰 합(실패하고 값이 남는다), 값의 가짓수와 같은 원소 수(순열), 가짓수보다 많은 원소.
- `cons_usum_signed.sv` [exp]: 부호 있는 원소의 unique와 합. 부호 확장된 항(가장 작은 합이 음수), `unsigned'`로 부호 없이 더한 같은 원소, 4비트 폭에서 도는 합, shortint, 부호 있는 합과 없는 합을 한 배열에 함께 건 경우(정렬된 쪽을 쓰지 않는다).
- `cons_usum_cond.sv` [exp]: 조건 아래의 unique와 합. 상태 조건과 난수 조건의 if, 함의, if-else, unique가 거짓이어야만 풀리는 합(가장 작은 합보다 작다), 합이 조건 아래인 경우. 마지막 경우는 빠듯한 합이 걸린 다른 배열을 함께 둬서 정렬된 쪽이 켜지게 한다: 정렬된 쪽의 제약을 unique와 상관없이 거는 변이를 잡는다.
- `cons_usum_state.sv` [exp]: unique와 합, 호출 사이의 상태. 바뀌는 목표 합, `constraint_mode`, `rand_mode`로 상태가 된 원소, x가 든 목표(실패하고 값이 남는다)와 회복, `randomize(null)`과 `randomize(목록)`, 두 객체, 바뀌는 배열 크기(0, 1, 가짓수와 같은 64, 넘는 65).
- `cons_usum_mix.sv` [exp]: unique와 합, 다른 기능과의 조합. 손으로 쓴 덧셈, 같은 배열의 두 합, 원소의 순서·범위 제약, soft, dist와 solve-before, 다른 변수까지 든 unique, 원소가 아닌 식의 합(`item * 2`, `item.index`), `randomize() with`, `std::randomize()`, 크기 제약이 있는 큐.
- `cons_usum_big.sv` [exp]: 큰 배열의 unique와 합. 8비트 48개(가장 작은 합 + 300), 6비트 64개(순열), 7비트 70개의 가장 작은 합과 가장 큰 합 근처, 풀 수 없는 합. 5초쯤 걸린다. 고치기 전 빌드는 시간 안에 끝나지 않는다.
- `cons_node_basic.sv` [exp]: 큰 합에서 마디(부분합)를 원소보다 먼저 굳히는 풀이(`CS::prepTree`, `CS::nodeFirst`)의 기본 동작. 바이트 1024개의 합 16000, 100000, 100과 큐 600개의 합이 맞는지, 호출마다 답이 달라지는지, 값이 0과 255로 쏠리지 않고 평균 둘레에 퍼지는지. 고치기 전 빌드는 퍼짐 검사에서 걸린다.
- `cons_node_edge.sv` [exp]: 경계. 가장 작은 합과 큰 합(해가 하나), 안쪽으로 1, 바깥으로 1(실패하고 값이 남는다), 10~100처럼 0에서 시작하지 않는 범위의 양 끝, 이 풀이를 쓰기 시작하는 항 수 앞뒤(31, 32, 33개), 둘씩 묶이지 않는 개수(77, 1000개).
- `cons_node_signed.sv` [exp]: 부호. -50~50인 int 원소(구간이 음수에서 시작), 부호 확장된 바이트, 음수뿐인 범위, `unsigned'`로 부호 없이 더한 같은 원소, 8비트에서 잘려 도는 합(구간으로 셈할 수 없어 전의 방식으로 푼다).
- `cons_node_mix.sv` [exp]: 다른 기능과의 조합. 모두 이어진 사슬(갈라지지 않아 그만둔다), 양 끝만 이어진 배열(아래에서 갈라진다), 원소가 아닌 식의 합, 가운데가 빈 값 집합(구간 안이지만 없는 합의 거부), 같은 배열의 두 합, soft, dist와 solve-before, 함의 안의 합, 2차원 배열의 행 합, 난수 인덱스.
- `cons_node_state.sv` [exp]: 호출 사이의 상태. 바뀌는 목표와 원소 한계와 배열 크기, constraint_mode, rand_mode로 상태가 된 원소, x인 목표(실패하고 값이 남는다)와 회복, 같은 클래스의 두 객체를 번갈아 푸는 경우. 지난 호출의 기록(Memo)과 준비 절이 섞여 틀린 답을 내지 않는지 본다.
- `cons_node_big.sv` [exp]: 큰 배열에서의 시간. 바이트 1024개 열 번(합 16000, 100000, 261000), 4096개, 범위가 1000에서 시작하는 16비트 2000개, 부호 있는 int 1000개. 6초쯤 걸린다. 고치기 전 빌드는 시간 안에 첫 줄도 내지 못한다.
- `cons_node_fail.sv` [exp]: 실패와 거부. 구간 안이지만 풀 수 없는 합(원소가 모두 짝수인데 홀수 합), 다른 제약으로 정해진 원소 때문에 안 되는 합, `randomize() with`로 더한 모순, 뿌리가 굳지 않는 합(부등식, 다른 난수 변수와 같은 합)과 solve-before가 있는 합(이 풀이를 쓰지 않는 길)의 답.
- `cons_osum_basic.sv` [exp]: 객체 배열의 `sum() with (item.속성)`이 그 객체의 첫 randomize()부터 풀리는지(with 절을 원소마다 묶어 난수 여부를 본다, `CS::withEach`). 고정 배열, 동적 배열, 큐, 같은 클래스의 두 번째 객체, 원소 16개, 호출마다 답이 달라지는지. 고치기 전 빌드는 첫 호출마다 실패한다.
- `cons_osum_edge.sv` [exp]: 경계. 원소 하나, 빈 배열, 가장 작은 합과 큰 합과 그 앞뒤, 마지막·처음·가운데만 난수이거나 난수 원소가 없는 배열(rand_mode), rand가 아닌 핸들 배열, 같은 객체가 두 자리에 든 배열, 마디 먼저 굳히기를 쓰는 40개.
- `cons_osum_mix.sv` [exp]: 다른 기능과의 조합. item.index, 조건식, 두 속성, xor/and/or/product, 구조체 멤버와 담긴 객체의 속성, foreach 범위, 파생 클래스 원소의 제약, 함의, 연관 배열, `randomize() with`, 같은 배열의 두 합.
- `cons_osum_state.sv` [exp]: 호출 사이의 상태. 바뀌는 목표, 새 객체로 바꾼 원소, 늘고 줄고 비는 배열, 켜고 끄는 rand_mode와 constraint_mode, 같은 클래스의 두 객체를 번갈아 푸는 경우(앞 객체의 마지막 원소가 상태일 때 다음 객체의 첫 호출).
- `cons_osum_fn.sv` [exp]: with 절 안의 함수 호출(18.5.12). 합을 받는 난수 변수, 인자가 먼저 정해져 맞을 수 없는 합(실패), 원소의 범위 제약, 상태만 인자인 호출, item.index가 인자인 호출, 합의 원소가 다른 호출의 인자일 때의 순서, 호출 안의 with 절 안의 호출.
- `cons_osum_fail.sv` [exp]: 실패와 회복. 범위를 벗어난 합, 원소 클래스의 제약과 부딪히는 합, `randomize() with`의 모순, x인 목표, 상태뿐인 원소의 맞지 않는 합. 실패하면 값이 남고 바로 다음 호출은 다시 풀린다.
- `cons_lazy_basic.sv` [exp]: 확인을 미루는 값 고르기(범위가 넓은 사슬)의 기본 동작. 부호 있는 int 1500개(위만 막힘), 부호 없는 32비트 1000개, 한계 없는 내림차순 1000개, 64비트 동적 배열의 엄격한 사슬. 제약을 지키는지, 호출마다 달라지는지, 넓은 범위에 퍼지는지. 고치기 전 빌드는 네 배쯤 걸려 시간 한도 언저리다.
- `cons_lazy_edge.sv` [exp]: 경계. 해가 하나뿐인 사슬(양 끝이 같은 값, 꼭 맞는 엄격한 사슬), int의 가장 작은 값·큰 값에 붙은 범위, 값이 둘뿐인 범위, 맨 위 비트를 넘나드는 64비트, 100비트 원소, 원소 0~6개(미루지 않는 작은 묶음).
- `cons_lazy_mix.sv` [exp]: 다른 기능과의 조합. soft와 `randomize() with`, dist, randc와 solve-before, 난수 인덱스, 객체 배열의 속성, unique, 상태 함수가 주는 한계, 같은 호출의 곱셈·합·덧셈이 든 묶음(미루지 않는 길), 서로 먼 값 몇 개만 갖는 원소가 낀 사슬(후보가 다 실패해 묶음을 다시 풀고 드문 해를 찾는 길).
- `cons_lazy_state.sv` [exp]: 호출 사이의 상태. 바뀌는 한계와 방향, 생겼다 없어지는 고정 원소, 바뀌는 배열 크기, constraint_mode, rand_mode로 끈 배열, 같은 시드의 재현성(사이에 다른 호출과 다시 푸는 호출이 끼어도 같다).
- `cons_lazy_fail.sv` [exp]: 실패와 막다른 길. 빈 범위와 자리가 모자란 엄격한 사슬(실패, 값은 그대로), 꼭 맞거나 빠듯한 자리(막다른 값이 나와 다시 푼다), 엇갈린 두 사슬, 비둘기집 꼴의 unique, 뺄셈·나눗셈·곱셈이 든 사슬.
- `cons_lazy_dist.sv` [exp]: 분포. 큰 사슬에서 한 원소만 남기고 고정했을 때 그 원소가 이웃 사이의 16가지 값을 고르게 갖는지(64비트, 맨 위 비트를 넘는 자리, 2의 거듭제곱에 맞는 범위와 어긋난 범위, 부호 있는 값, 맨 앞 원소), 두 원소가 남을 때 열 가지 쌍이 다 나오는지.
- `cons_gap_basic.sv` [exp]: 엄격한 사슬의 자리 세기(굳은 이웃 사이에 남은 원소 수만큼 범위를 좁힌다)의 기본 동작. 올라가는 int 1000개, 내려가는 부호 없는 32비트 800개, 값 10001개에 600개, 64비트 동적 배열, 견주기의 네 가지 꼴(`<`, `>`, `!(<=)`, `!(>=)`). 제약을 지키는지와 호출마다 값이 바뀌는지.
- `cons_gap_edge.sv` [exp]: 경계. 값의 수와 원소 수가 꼭 같은 범위(0, int의 가장 작은 값·큰 값에 붙은 것), 하나·셋 남는 범위, 부호 없는 32비트의 양 끝, 8비트 값 256개를 다 쓰는 사슬(부호 있는 것과 없는 것), 64비트의 끝, 100비트 원소(세지 않는 길).
- `cons_gap_mix.sv` [exp]: 다른 기능과의 조합. 엄격한 것과 아닌 것이 섞인 사슬, 엇갈린 두 배열, 격자 꼴, 부호가 다른 견주기와 폭이 다른 견주기(세지 않는 길), 난수 조건에 따라 방향이 바뀌는 사슬, soft와 `randomize() with`, 사슬에 걸린 `!=`(자리 세기로는 드러나지 않는 막다른 값: 다시 푼다).
- `cons_gap_state.sv` [exp]: 호출 사이의 상태. 바뀌는 한계와 방향, 생겼다 없어지는 고정 원소(사이의 자리가 꼭 맞거나 하나 남는다), rand_mode로 끈 원소, constraint_mode, 같은 시드의 재현성.
- `cons_gap_fail.sv` [exp]: 실패. 값이 원소보다 하나 적은 범위, 고정 원소 사이·앞·뒤의 자리가 모자람, 돌아오는 사슬, 8비트에 257개, int의 양 끝에서 자리가 모자람. 실패하면 값은 그대로고, 풀 수 있게 바꾸면 다시 풀린다.
- `cons_gap_dist.sv` [exp]: 해를 버리지 않는지. 큰 사슬에서 한두 세 원소만 남기고 고정해 가능한 조합이 모두 나오는지(가운데, 0을 넘는 자리, 맨 앞·맨 뒤(형의 끝), 상수 한계 아래, 부호 없는 맨 위 비트, 같아도 되는 자리가 낀 사슬과 난수 조건의 견주기, 부호 없이 견준 한계). 조합의 수만 찍는다. 범위를 하나 좁게·넓게 세는 변이, 엄격하지 않은 변을 엄격하게 보는 변이, 부호를 안 보는 변이, 조건부 견주기를 참으로 보는 변이를 잡는다.
- `cons_off_basic.sv` [exp]: 0에서 시작하지 않는 범위의 큰 합(`prepTree`의 `왼쪽 <= 부모 - lo` 회로를 값의 범위만큼 좁게 만든다)의 기본 동작. 1~2001, -3000~-1000, -1000~1000, 1000~3000인 int 300~500개의 합과 범위가 맞는지, 호출마다 답이 달라지는지, 값이 양 끝으로 쏠리지 않는지, 0을 걸친 범위에서 두 부호가 다 나오는지.
- `cons_off_edge.sv` [exp]: 경계. 합의 구간이 2의 거듭제곱에 꼭 맞는 범위(-16~15)와 한 칸 넘는 범위, 1~16, -16~-1, 합이 int의 양 끝 근처인 범위(폭을 좁힐 수 없다), 값이 하나뿐인 범위, 64비트 원소(양수, 음수, 0을 걸침). 가장 작은 합과 큰 합, 안쪽으로 1, 바깥으로 1.
- `cons_off_mix.sv` [exp]: 다른 기능과의 조합. 원소마다 다른 범위(상태 배열의 한계), 부호 있는 바이트와 부호 없는 바이트를 넓혀 더한 합, `item + 100`의 합, 양 끝만 이어진 배열과 가운데가 빈 값 집합과 soft와 `randomize() with`, 같은 배열의 두 합. 7초쯤 걸린다.
- `cons_off_state.sv` [exp]: 호출 사이의 상태. 범위의 시작이 0, 양수, 음수, 0을 걸친 범위로 옮겨 가는 같은 제약, 바뀌는 배열 크기(32개 앞뒤 포함), rand_mode로 굳힌 원소, constraint_mode, 번갈아 푸는 두 객체, 같은 시드의 재현성.
- `cons_off_fail.sv` [exp]: 실패와 거부. 구간 바로 밖의 합, 부호가 반대인 합, 홀수뿐인 원소의 홀짝이 안 맞는 합, `randomize() with`로 더한 모순, x인 목표. 실패하면 값이 그대로 남고, 풀 수 있게 바꾸면 다시 풀린다.
- `cons_off_dist.sv` [exp]: 해를 버리지 않는지. 원소 48개에서 한 마디 아래의 이웃 둘만 남기고 굳혀 가능한 조합이 모두 나오는지(범위 5~9, -9~-5, -2~2, 15~17, -17~-15). 회로를 한 비트 좁히거나 부등호를 엄격하게 한 변이를 잡는다. 서로 다른 가지의 둘은 고치기 전부터 조합 일부가 나오지 않아 양 끝의 합만 본다(TASKS.md 세션 31).
- `cons_spread_basic.sv` [exp]: 큰 합에서 몇 원소만 열려 있을 때의 마디 값 퍼짐(`CS::nodePick`, `NSt`)의 기본 동작. 원소 48개에서 서로 다른 가지의 둘(a[0]과 a[47] 등)이나 셋만 5~9로 열고 나머지를 굳혀, 가능한 조합(5, 4, 3, 2가지, 셋은 19가지)이 모두 나오는지. 고치기 전 빌드는 가운데 조합만 낸다.
- `cons_spread_edge.sv` [exp]: 경계. 합이 구간의 끝과 끝에서 한 칸, 값이 둘뿐인 원소(0과 1), 트리 가운데의 경계에 놓인 열린 원소(15/16, 23/24, 31/32), 항 31·32·33개, 음수 범위와 0을 걸친 범위.
- `cons_spread_mix.sv` [exp]: 다른 기능과의 조합. rand_mode(0)로 굳힌 원소, `randomize() with`로 굳힌 원소, 바이트의 `sum() with (int'(item))`, 큐, 열린 두 원소 사이의 제약(같지 않다, 순서), 넓은 원소 하나와 좁은 원소 열(범위가 서로 다른 열린 원소).
- `cons_spread_state.sv` [exp]: 호출 사이의 상태. 호출마다 옮겨 가는 열린 자리와 목표, 모두 열린 합과 둘만 열린 합을 번갈아, 두 객체를 번갈아, rand_mode를 껐다 켜기, 같은 시드의 재현성.
- `cons_spread_fail.sv` [exp]: 실패와 거부. 열린 원소로 닿지 못하는 목표(바로 밖 한 칸), 홀짝이 맞지 않는 목표, `randomize() with`로 더한 모순, x인 목표. 실패하면 값이 남고, 풀 수 있게 바꾸면 모든 조합이 다시 나온다.
- `cons_spread_dist.sv` [exp]: 분포. 열린 둘은 다섯 조합이 고르게(1000번에 저마다 140~260), 열린 셋은 가운데가 더 자주, 모두 열린 합은 평균 둘레에, 끝에 가까운 합은 끝 쪽에 몰리는지(양 끝으로 쏠리지 않는지), 넷마다 하나씩 열린 합.
- `cons_root_basic.sv` [exp]: 뿌리의 값이 굳지 않은 큰 합(`sum() < k`, `> k`, `<=`, `>=`, `inside`)에서 합의 값을 먼저 고르는 풀이(`CS::rootFirst`)의 기본 동작. 바이트 1024개에서 제약이 맞는지, 호출마다 합과 원소가 달라지는지, 원소가 양 끝으로 쏠리지 않는지. 고치기 전 빌드는 시간 안에 끝나지 않는다.
- `cons_root_edge.sv` [exp]: 경계. 합이 가장 작은 값이나 가장 큰 값 하나로 몰리는 한계, 값이 하나뿐인 구간과 세 칸짜리 구간, 가장 작은 합 바로 위 한 칸, 아무것도 막지 않는 한계, 음수 범위와 0을 걸친 범위의 부호 있는 합, 항 31·32·33개.
- `cons_root_mix.sv` [exp]: 다른 기능과의 조합. 합이 다른 난수 변수와 같은 제약(그 변수에 범위, dist, 나머지 식), 난수 한계와 견주는 합, 난수 조건 아래의 합, 한 배열에 걸린 두 합(`item.index`로 앞 절반만 더한 합과 전체), 큐와 soft 한계, `randomize() with`.
- `cons_root_state.sv` [exp]: 호출 사이의 상태. 호출마다 옮겨 가는 한계, rand_mode(0)로 굳힌 원소, 난수였다가 상태가 되는 한계, constraint_mode, 바뀌는 배열 크기(32개 앞뒤), 번갈아 푸는 두 객체, 같은 시드의 재현성.
- `cons_root_fail.sv` [exp]: 실패와 거부. 닿을 수 없는 한계, 빈 구간, 구간 안에 풀 수 있는 합이 없는 것(짝수뿐인 원소에 홀수 하나만 든 구간), `randomize() with`로 더한 모순, x인 한계와 0인 한계. 실패하면 값이 남고, 풀 수 있게 바꾸면 다시 풀린다.
- `cons_root_dist.sv` [exp]: 분포. 아무것도 막지 않는 합(4비트 64개)은 평균 480 둘레에 표준편차 37쯤으로, 평균보다 한참 아래·위의 한계는 한계 바로 옆에 몰리되 한 값만 나오지는 않게, 평균을 담은 구간은 가운데가 더 자주. 고치기 전 빌드는 여섯 검사에서 걸린다.
- `cons_memo_basic.sv` [exp]: 펼친 논리식 다시 쓰기(`Sat::Tape`)의 기본 동작. 같은 객체를 같은 상태로 거듭 풀 때 제약을 지키고 답이 달라지는지(사슬, 덧셈이 낀 짝, `unique`), 같은 클래스의 다른 객체, 사이에 낀 `randomize(null)`.
- `cons_memo_state.sv` [exp]: 호출 사이에 바뀌는 상태. 기록의 앞(범위)·끝(마지막 제약의 상수)·가운데(묶는 자리)에서 달라지는 경우, 두 상태를 번갈아 쓰기, 풀 수 없는 상태를 지나 돌아오기, 상태가 고르는 가지.
- `cons_memo_size.sv` [exp]: 난수 변수의 집합이 바뀌는 경계. 배열 크기 0~220(짧아지고 길어진다), `rand_mode`로 변수가 상태가 되는 경우, `constraint_mode`, `randomize(목록)`, 큐의 넣고 빼기.
- `cons_memo_objs.sv` [exp]: 한 제약 블록을 쓰는 여러 객체와 호출 자리. 크기·상태가 다른 두 객체 번갈아 풀기, 호출한 쪽 변수를 읽는 with 절 둘, 물려받은 제약, 핸들 배열.
- `cons_memo_mix.sv` [exp]: 다른 기능과의 조합. 다 편 뒤에 더하는 것(randc의 순환, soft, dist의 상태 가중치, solve-before)과 여러 번 펴는 것(난수 인자의 함수 호출, 제약으로 정하는 큐 크기).
- `cons_memo_many.sv` [exp]: 기록 자리(16개)보다 많은 제약 블록(매개변수 클래스의 특수화 19개)을 돌려 가며 풀기, 버려진 기록으로 돌아오기, 사이에 낀 `std::randomize()`.
- `cons_sparse.sv` [exp]: 해가 드문 제약의 분포(`x % 상수 == k`의 16~96비트, 서로 먼 값 셋, 구멍 난 구간, 두 구간)와 난수 나눗수(`x % y == k`), 곱(`a * b == p`).
- `cons_assoc.sv` [exp]: 연관 배열의 난수 인덱스. 상태·난수 원소, 음수·좁은·넓은 키와 키 형 없는 배열, 없는 키(해가 없고 원소가 생기지 않는다), 배열의 배열, 인덱스의 x.
- `assoc_key_conv.sv` [exp]: 연관 배열 인덱스의 키 형 변환(좁은 부호 없는 값은 0으로 늘린다), exists·delete·first·next.
- `cons_unsup.sv` [exp]: 아직 풀지 못하는 제약은 경고를 내고 그 제약만 뺀다. 지원하게 되면 여기서 빼고 해당 테스트로 옮긴다.
