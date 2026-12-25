# 설계 메모

코드만 봐서는 알기 어려운 약속과 Icarus에서 실측한 동작을 적는다.

## 흐름과 파일
전처리·lexer(`preproc` `lexer`) → parser(`parser` `parser_items`, AST는 `ast.h`) → elaboration(`elab` `types`) → 바인딩(`bind_expr` `bind_sys` `bind_stmt`, 결과는 `BX`) → 실행 노드(`lower`, `nodes.h`의 `Ex`/`Lx`)와 명령 목록 `Instr` → 이벤트 커널(`sched` `net` `sim`). 출력·파일·난수는 `sys` `format`, 배열·문자열 메서드는 `methods`, 파형은 `vcd`, 모듈 경로 지연과 SDF는 `specify`, 타이밍 체크와 지연 신호는 `tcheck`, 클래스는 `class`, 내장 package std는 `std`, union과 패턴 매칭은 `pattern`, randsequence는 `randseq`, 난수화는 `rand`, 제약 풀이는 `cons`와 `sat`, 미구현 기능은 `stubs`.

## 값과 식
- 4-state 부호화 (a,b): 0=(0,0), 1=(1,0), z=(0,1), x=(1,1). 64비트 이하는 `ev()`, 넓은 값은 `evw`, 실수는 `evr`, 일반 값은 `evv`/`evp`.
- `bind()`는 자기 결정 형을 주고, `lowerCtx(b,W,S)`가 더 넓은 문맥에서 다시 계산한다. `fold()`가 `isConst`와 `cv`를 정한다.
- 포트는 `Signal::alias/aLeaf/aLsb/aPart`로 합친다. lowering 때 `rootSig`로 뿌리를 찾는다.
- unpacked 배열·struct에 쓰기는 원소별로 제자리에서 한다(storeTree).

## 이름과 선언
- 이름은 선언 뒤에만 보인다. `SrcLoc::seq`(전처리 뒤의 토큰 순번)를 비교하므로 매크로나 include 안에서도 맞다. 함수·task·class·계층 이름은 예외다.
- 컴파일 단위마다 `$unit` 범위가 하나다(`Elab::unitOf`). `-u`가 없으면 모든 파일이 한 단위다.
- 변수의 구동 검사(6.5)는 바인딩 때 `noteW`가 (신호, 비트 범위, 종류)를 모으고, connect 뒤에 `checkMixed`가 겹침을 찾는다.
- 복합 대입(`a[f()] += 1`)은 `freezeIdx`가 부작용이 있는 첨자를 임시 변수에 담아 한 번만 계산한다.
- class 특수화는 (클래스, 인자 값) 열쇠로 한 번만 만들고, 몸체는 나중에 바인딩한다. 메서드 호출은 가상이면 객체의 vtable, 아니면 바로 부른다.
- `package std`는 std.cpp 안의 SV 소스를 사용자 코드보다 먼저 읽어 만든다(소스에 그 이름들이 나올 때만). 동작은 `$_mbox_*`, `$_sem_*`, `$_proc_*` 내부 task이고 상태는 `ClassObj::native`에 있다. 형 없는 mailbox에는 `BoxEx`가 값과 타입을 함께 넣는다. 스스로를 `kill()`하면 `killSelf()`가 표시만 하고, 호출에서 빠져나온 뒤 끝낸다.
- `.p({a,b})` 꼴의 포트는 `connectConcat`이 구성원의 방향에 맞게 조각마다 연결한다.

## 실행
- 영역 순서는 LRM 4.5: Active → Inactive → NBA → Observed → Reactive → Postponed. `sim.stepEnd`는 매 시각 끝($monitor, VCD), `sim.postponed`는 한 번($strobe).
- `ThreadRef`는 `gen`이 같을 때만 유효하다. 깨우거나 죽이면 gen이 늘고, Thread 객체는 재사용한다.
- 정적 이벤트 제어는 시작할 때 `registerStatic()`으로 한 번 등록하고, 동적 대기는 `DynWait`를 쓴다.
- 함수는 C 스택에서 중첩 실행되므로 1GB 스택 스레드에서 돈다. ivtest는 메모리 3GB 제한으로 돌린다.
- net 강도는 구간 `(lo+7)<<4|(hi+7)`. 모두 strong이면 단어 연산을 쓴다. gate 지연은 `CaNode::delayed`의 관성 지연.
- `SysTask::run` 반환값: 0 계속, 1 대기 후 다음 명령, 2 대기 후 같은 명령, 3 스레드 끝.
- 종료 코드: 컴파일 오류 2, `$fatal` 1, `$finish` 0. 런타임 메시지는 vvp처럼 stdout에 낸다.

## union, 패턴, randsequence
- unpacked union은 멤버마다 칸이 있는 Agg::Struct이고, 마지막에 "지금 멤버의 번호" 칸이 하나 더 있다(`Agg::ut`가 타입). tagged면 그 번호가 태그다. 태그 없는 union에서 다른 멤버를 읽으면 `overlay()`가 LSB를 맞춰 옮기고, 쓰면 `Loc::utag/un`으로 저장할 때 번호를 바꾼다.
- packed tagged union은 멤버 최대 폭(`Type::l`) 위에 태그 비트가 있다. 멤버 접근은 `BO::Sel`의 `n2`가 멤버 번호+1이고, 태그가 다르면 실행 시 오류다(읽기는 기본값, 쓰기는 무시).
- 패턴 변수의 범위는 패턴 식의 주소를 열쇠로 `Scope::blocks`에 둔다. 문장에서는 프레임 칸에 복사하고, `?:`에서는 값의 부분을 가리키는 alias다.
- randsequence의 생성 규칙은 같은 Code 안의 서브루틴이다(`Op::RandSeq`). 프레임의 0번 칸(`RsLink`)에 부른 프레임과 돌아갈 곳이 있고 `up`은 바깥 프레임이라, 재귀와 disable이 따로 처리 없이 된다. rand join은 항목 하나마다 `RS_NEXT`에서 `RS_JOIN`으로 돌아간다.
- 타입 비교(`tyMatch`, 6.22.1)와 대입·인자에 쓰는 동등(`tyEquiv`, 6.22.2)은 다르다.

## 난수화 (18장, `rand.cpp`)
- randomize(), std::randomize(), rand_mode(), constraint_mode(), srandom(), get/set_randstate()는 모두 `BO::Randomize`인 BX다(`BX::n`이 종류 `RK_*`, `aux`가 `RandCall`). `lowerRandomize`가 `FnEx`로 바꾼다. 이 이름들은 클래스에 멤버로 선언돼 있지 않아서 `bindMethod` → `randMethod`로 오고, 클래스 안에서 이름만 쓴 호출은 `bindCall`이 `this`를 붙인다(`randBuiltin`). 정의하지 않은 pre/post_randomize 호출은 빈 문장이다.
- 객체의 난수 상태는 `ClassObj::rng`다. `new` 식이 만든 스레드의 다음 난수로 정한다(`rngFork`, 18.14.3). 객체의 randomize()는 맨 위 객체의 `rng`만 쓰고(객체 멤버도 같이), std::randomize()는 스레드의 난수를 쓴다. 얕은 복사는 `rng`와 `rs`도 복사한다(8.12).
- `ClassObj::rs`(`RandState`)는 rand_mode, constraint_mode, randc 순환을 처음 쓸 때 만든다. 정적 속성과 정적 제약의 상태는 `gStatic` 하나다. rand_mode는 `p3[2].1`(속성 번호, 원소의 위치, 멤버 번호) 꼴의 경로로 두고, 경로에 없으면 바깥 것을 따른다. 변수에 쓰면 그 아래 원소의 상태는 지운다. 큐의 원소는 위치로 보므로 넣고 빼면 가리키는 원소가 달라진다.
- randomize() 순서(`randomizeObj`): `preObj`가 pre_randomize를 부르고 켜져 있는 rand 객체 멤버로 내려가 객체 목록을 만든다(고리는 `seen`으로 끊는다) → 켜져 있는 제약(`consOn`)이나 with 절이 있으면 난수 자리를 `SolveVar`로, 난수 동적 배열·큐를 `SolveArr`로 등록해 `solveAll` → `solveCons`로 푼다(제약이 배열의 크기를 정하면 배열을 맞추고 다시 등록해 이어서 푼다. 풀리지 않으면 값을 바꾸지 않고 0을 돌려주며 post_randomize도 부르지 않는다) → 객체마다 rand 변수의 값을 복사해 `walk`로 난수 자리를 채우고(풀이기가 정한 자리는 그 값) `storeVal`로 쓴다(기다리는 프로세스가 깬다) → post_randomize. randomize(a, b)와 randomize(null)은 맨 위 객체에만 적용된다(`RandRt`).
- 형별 규칙(18.4): 정수는 x, z 없는 값, enum은 이름 있는 값, 배열은 크기를 그대로 두고 원소만, unpacked 구조체는 rand가 붙은 멤버만, 객체 핸들은 바꾸지 않고 가리키는 객체를 같이 난수화한다. randc는 값이 65536개 이하면 순열을 한 칸씩 섞어 가며 내고(`RandCycle::perm`), 넘으면 지나온 값을 모아 둔다(`used`).

## 제약 풀이 (18.5, `cons.cpp` `sat.cpp`)
- 제약 블록은 `ConsProg`(식, 함의, if-else, foreach, unique인 `CItem`의 목록)로 바인딩해 둔다. 클래스의 것은 `bindClassCons`가 클래스 scope에서(`classCons`로 찾는다. 같은 이름은 기반 클래스의 것을 바꾼다), with 절은 `bindWithCons`가 한다. with의 이름 찾기(18.7)는 AST를 미리 고쳐서 한다(`WithRw`): 클래스에서 찾을 이름 `x`를 `$randomize.x`로 바꾸고, 숨은 변수 `$randomize`(`RandCall::self`)에 난수화하는 객체를 담는다. `this`는 `$randomize`로, `local::x`는 `x`로 바꾼다. 그래서 남은 `local::`은 with 밖의 것이고 오류다.
- 풀이는 호출마다 새로 한다(`solveCons`). 난수 변수는 저장 위치(`Value*`와 비트 범위)로 알아본다. `randomizeObj`가 난수 자리를 `SolveVar`로 등록해 두고, 제약 식의 lvalue를 `Lx::loc`로 계산해 그 위치가 등록돼 있으면 난수 변수, 아니면 상태다. 꺼 둔 변수(rand_mode), randomize(목록)에 없는 변수, 난수가 아닌 객체 멤버가 따로 처리 없이 상태가 된다.
- 난수 변수에 기대지 않는 부분식은 보통 식처럼 `lower`해서 계산한다(함수 호출, 실수, 문자열 다 된다). 기대는 부분만 비트 단위 논리식으로 펼친다: `CS::ctx/self/cond`가 `lowerCtx/lowerSelf/lowerBool`의 폭·부호 규칙을 그대로 따른다. 값은 `BV`(비트 리터럴들과 "x가 있다"는 리터럴 하나), 조건은 `B3`(참 리터럴, 거짓 리터럴. 둘 다 아니면 x)다. x가 낀 값은 통째로 x로 보고, 제약은 참일 때만 만족한다. 0으로 나누거나 상태 변수에 x가 있는 해는 버려진다(18.3).
- 연산의 회로: 덧셈은 올림 사슬, 곱셈은 부분곱의 합(상수 비트가 많은 쪽을 승수로), 나눗셈은 윗자리부터 한 비트씩 빼 보는 회로다(`udivmod`. 2의 거듭제곱 상수는 자리 옮김, 부호가 있으면 크기로 나눠 부호를 붙인다). `q*d + r == n` 관계로 두면 값이 정해진 쪽에서도 탐색이 필요해 큰 상수 나눗수에서 풀이기가 포기했다. 게이트는 해시(`Gates`)로 중복을 없애고 상수는 만들 때 접는다.
- SAT 풀이기(`Sat`): 감시 리터럴 둘, 1UIP 학습, 활동도 힙, 재시작, 가정(assumption). 절에 같이 나온 변수를 union-find로 묶어 서로 무관한 묶음(`scope`)마다 따로 푼다. 게이트의 출력은 결정하지 않는다. 풀이기와 게이트 해시는 호출 사이에 메모리를 다시 쓴다(`gWork`).
- 값 고르기(`CS::pick`): 변수를 하나씩(넓은 것부터, 같은 폭은 섞어서) 정한다. 전 범위에서 뽑은 후보 3개를 가정으로 넣어 보고(단위 절로 이미 정해진 비트는 그 값을 쓴다: `x < 1000`의 윗자리), 안 되면 SAT로 최솟값과 최댓값을 구해 그 사이에서 24번까지 뽑아 보고, 그래도 없으면 결정 방향을 섞어 푼 답을 쓴다. 정한 값은 단위 절로 굳히고, 정해진 변수는 그 묶음의 풀 범위에서 뺀다. 변수 하나에 쓰는 conflict가 500을 넘으면 더 뽑지 않고 풀이기의 답을 쓴다. 구간 꼴은 고르게 나오고, 드문드문한 해는 고르지 않고 느리다(TASKS의 1d). 단위 절로 정해진 비트는 풀린 적이 없을 수 있으므로(혼자인 1비트 변수) 답은 `fixed`를 먼저 보고 읽는다(`valOf`).
- foreach(18.5.8.1): 바인딩할 때 반복 변수를 숨은 변수(`hiddenVar`, 정적 `Signal`)로 만들고 차원마다 `FDim`(변수, 그 차원의 배열 식, 형)을 둔다. 풀 때 `CS::each`가 지금 있는 원소마다 변수에 인덱스를 넣고 본문을 편다. 반복 변수는 상태이므로 `arr[i]`는 보통의 원소 참조다.
- 난수 인덱스: 좌변의 자리를 `Lx`로 구할 수 없으면(`walked`) `CS::places`가 가리킬 수 있는 자리를 조건과 함께 늘어놓는다(`Pl`: 원소마다 "인덱스 == 그 위치"). `ref`가 조건으로 골라 합친다. 어느 조건도 참이 아니면(범위 밖) x다. 배열 원소, 그 위의 멤버·객체 속성, 상태 배열에 다 쓴다. 벡터의 비트·부분 선택은 값에서 고른다(`pickSel`). 연관 배열의 난수 인덱스는 아직 안 된다(경고).
- 축약 메서드(18.5.8.2, `CS::reduce`): 원소(with가 있으면 그 식)를 차례로 더한다. 폭과 빈 배열의 값은 methods.cpp와 같다. with 절의 `item`은 원소의 사본을 담은 `Signal`이라, 펴는 동안 `alias`에 그 원소의 자리를 적어 두고 `item`을 그 자리로 읽는다(상태로 계산되는 부분은 사본을 읽는다).
- unique(18.5.5, `CS::uniq`): 구성원(변수, 배열, 배열의 구간)의 잎 값을 모아 둘씩 다르다는 조건을 건다. 값의 가짓수보다 많으면 바로 거짓이다.
- 배열 크기(18.5.8.1): `randomizeObj`가 켜져 있는 난수 동적 배열·큐를 `SolveArr`로 알려 준다. 제약이 그 `size()`를 쓰면 크기는 32비트 SAT 변수가 되고(`sizeBV`, 그 배열은 `pend`), 그 배열의 원소를 보는 제약은 이번에는 뺀다(`touch`가 `Defer`를 던진다). 원소를 이미 본 뒤에 크기가 쓰이면(`redo`) 처음부터 다시 편다. 크기만 골라 `solveCons`가 2를 돌려주면 rand.cpp의 `solveAll`이 배열을 그 크기로 맞추고(`Resized`, 그 자리에서 바꾸고 실패하면 되돌린다) 자리를 다시 알려 준 뒤 또 부른다. 크기가 정해진 배열(`fixed`)의 `size()`는 상태다. 안쪽 배열의 크기는 바깥이 정해진 다음 번에 정한다. 크기를 쓴 제약이 모두 미뤄졌으면 지금 크기로 굳힌다.
- 크기를 먼저 정하므로 그 크기로는 원소를 풀 수 없을 수 있다(`s.size() inside {[2:5]}; s.sum() == 20`에서 크기 2). 그러면 `solveAll`이 배열을 되돌리고 그 크기 조합을 빼고(`tried`) 다시 고른다(16번까지). 위쪽이 열린 크기(`size() > 3`)는 가능한 최솟값과 `SizeCap`(10000) 사이에서 고른다.
- 꼭 지킬 제약이 풀린 뒤, 값을 고르기 전에 "지킬 수 있으면 지키는 것"을 차례로 굳힌다(`CS::prefer`, `ask`: 그 리터럴을 가정해 풀리면 단위 절로 더한다). 순서는 randc의 순환, soft, dist다.
  - soft(18.5.14): 펴는 동안 `softs`에 (리터럴, 우선순위, 쓴 난수 변수)를 모은다. 우선순위는 with 절이 가장 높고, 그다음은 객체의 순서(`ConsUse::rank`: 담는 객체가 담긴 객체보다 높다), 같은 객체에서는 뒤에 나온 것이 높다(파생 클래스가 뒤다). 조건 안의 soft는 감싼 조건의 "빠져나갈 리터럴"(`esc`)과 OR한다. `disable soft v`는 같은 목록에 끼워 두고, 우선순위순으로 내려가다 만나면 그 아래의 soft 중 v를 쓴 것(`bitsOf`가 `trace`에 적는다)을 버린다.
  - dist(18.5.4): 항목마다 `식 inside {항목}`을 바인딩해 두고(`DItem`), 풀 때 가중치(상태 식. `[lo:hi] := w`는 값의 수를 곱한다)가 0보다 큰 항목들의 OR을 꼭 지킬 제약으로 낸다. 어느 항목에 들지는 `prefer`가 가중치대로 뽑아 물어 보고, 다른 제약 때문에 안 되면 그 항목을 빼고 다시 뽑는다. 항목 안의 값은 `pick`이 고른다. default 항목은 "다른 어느 항목에도 없다"다.
  - solve a before b(18.5.10): `pick`이 변수를 하나씩 그 변수의 가능한 값 중에서 고르므로, 고르는 순서만 a가 b보다 앞서게 한다(`CS::order`, 위상 정렬. 순환이면 경고하고 무시). randc는 늘 맨 앞이다.
  - 제약에 나온 randc(18.4.2): `SolveVar::cyc`가 순환 상태다. 이번 순환에서 이미 나온 값을 막는 절을 스위치 리터럴과 함께 넣고(`cycles`), 스위치를 켠 채 풀리지 않으면 새 순환을 시작한다(`newCyc`). 풀이가 성공하면 rand.cpp가 고른 값을 순환에 적는다(`randcTake`. 제약이 없을 때의 `cycleNext`와 같은 상태를 쓴다).
- 아직 풀지 못하는 것은 조용히 무시하지 않는다. 실행할 때 그 제약이 난수 변수에 기댈 때만 경고하고(연관 배열의 난수 인덱스, 난수 인자의 함수 호출) 그 제약만 뺀다. 풀이에 실패하면 이유(만족할 수 없는 제약의 위치, x가 있었는지, 포기)를 경고로 찍는다. randomize(null) 같은 검사 호출은 찍지 않는다.
- 검증: `tools/fuzz_cons.py`가 무작위 제약 식을 만들어 난수 변수의 모든 값 조합(4096가지)에 대한 식 계산과 견준다(해가 있을 때만 1인지, 고른 값이 식을 만족하는지). `--arr`은 배열 제약(난수 인덱스, foreach, 축약 메서드, unique, size())을 같은 방법으로 본다.

## 경로 지연과 포트 (`-gspecify`)
- 경로 지연은 출력 포트 신호의 드라이버(`CaTarget::mp` → `MpDrv`)에 걸린다. 비트마다 새 값의 도착 시각을 `ModPath::at`이 정한다: 가장 최근에 바뀐 입력들의 경로 중 조건이 참인 것의 최소 지연. `ifnone`은 같은 (입력, 출력)의 조건 경로가 모두 거짓일 때만 쓴다. 지연보다 짧은 펄스는 없앤다.
- 입력 변화 시각은 `watch`가 sens 목록 맨 앞에서 기록한다. 경로가 있는 출력 포트는 부모 net과 합치지 않고 `TranLink(port)`나 연속 대입으로 잇는다.
- 안에서 구동하는 input 포트와, 안에서 구동하지 않으면서 폭이 다른 output 포트는 inout으로 바꾸고 경고한다(23.3.3.1). 폭이 다른 output은 `assignConv`로 확장한다.
- tranif의 지연은 `TranLink::dly`, 스위치가 읽는 net의 강도만 바뀌어도 `Resolver::sdep`이 스위치를 다시 계산한다.
- `a <= @(ev) b`는 fork한 스레드가 문장이 실행되는 자리에서 바로 기다리기 시작하고(`Op::Fork`의 fl 2), 이벤트가 나면 NBA 영역에 대입을 예약한다.
- 포트 버퍼(`-ginterconnect -gspecify`, 32.4.4): input·output 포트를 바깥 net과 합치지 않고 `IcDrv`(연속 대입 노드 `CaNode::ic`, `Elab::icNode`)로 잇는다. 비트마다 값과 강도(`Iv`)를 옮기고 SDF의 INTERCONNECT, PORT 지연(전이 12개, `EDGE` 표)을 둔다. 지연은 받은 값의 전이(전 값 → 새 값)로 고르고, 지연보다 짧은 펄스는 없앤다. 예약한 시각이 바로 지금이면 그 값은 먼저 내보낸다(Icarus의 `vvp_fun_intermodpath`와 같다). 강도만 바뀌면 지연 없이 넘긴다. 예약과 도착(`sched`, `run`)은 경로 지연의 `MpDrv`와 함께 `PendDrv`에 있다. 읽는 비트의 강도를 resolver가 따로 계산하면 그 결과(`Src::res`)를 바로 읽는다. 버퍼는 실제 인자가 신호 조각이나 그 연결(`{a, b[3:0]}`)일 때만 둔다. 스트리밍 연결(`{<<{a, b}}`)은 비트 순서가 달라 버퍼 없이 전처럼 잇는다(`plainConn`).
- 버퍼를 두는 포트(`connectPort`의 `icOk`): 폭이 같은 4값 벡터로, input은 net 포트에 net·변수나 그 묶음을 이은 것, output은 안에서 구동하고 바깥 조각이 모두 드라이버가 하나뿐인(포트도 아니고 net 지연도 없는) 신호인 것. 나머지(inout, 이어지지 않은 포트, 식·상수 연결, 바깥에 다른 드라이버가 있는 output, 경로 지연의 목적지 output)는 전처럼 합치거나 잇고, SDF가 그 포트를 부르면 `Could not find intermodpath!`라고 한다. 합쳐진 output이 부하로 적히면 그 net이 먹이는 버퍼들에 지연을 준다(`icFed`).
- INTERCONNECT의 출발 포트가 부하와 같은 net인지는 버퍼와 포트 `TranLink`를 union-find로 묶어 본다(`icSameNet`). 없거나 다른 net이면 경고하고 부하에 그대로 적용한다(32.4.4). 지연은 부하 포트가 있는 모듈의 시간 단위로 맞춘다. 한 부하 비트에 출발 포트마다 다른 지연은 따로 두지 못해 마지막 값을 쓰고 경고한다. 경로 지연 단계가 버퍼 뒤에 붙으면 논리값으로 넘긴다(버퍼의 `CaNode`는 `isIv`가 아니고, `IcDrv::put`이 `mp`가 붙은 대상에는 값만 넣는다). SDF 항목의 계층 이름은 스코프별 이름표(`Sdf::kid`)로 찾는다.

## 타이밍 체크와 지연 신호 (31장, `tcheck.cpp`)
표준 문서가 저장소에 없어 [기억]은 31장을 기억으로 적은 것이다.
- `TStream`: 단자 하나의 값 흐름. 키는 (인스턴스, Symbol, leaf, lsb, 폭)이라 같은 변수에 이은 두 포트도 지연이 따로다. 바뀔 때마다 `dly`만큼 늦춰 전달하고(짧은 펄스도 통과) 도착하면 지연 신호(숨은 변수 `out` → 연속 대입)를 먼저 갱신한 뒤 체크에 알린다. 같은 시각에 도착하는 값은 원래 (시각, delta)가 다르면 다른 delta에 전달해(`Batch`) 클록과 NBA 데이터의 앞뒤를 지킨다.
- `TChk`: 판정은 도착 순서로 하되 원래 시각으로 계산한다. x = 데이터 시각 - 기준 시각일 때 위반은 `-s < x < h`. `$setup $removal`은 s만, `$hold $recovery`는 h만, `$recrem(ref, data, recovery, removal)`은 h=recovery, s=removal. x가 0이면 s와 h가 모두 양수이거나, s=0, h>0이고 데이터가 나중에 처리될 때만 위반. 보고 시각과 notifier는 늦춘 신호가 도착한 때다.
- 전이 번호 = 이전*3 + 다음, z는 x로 본다. 에지 없는 단자는 값이 바뀌면 사건, 벡터의 에지는 LSB, 벡터의 여러 비트가 함께 바뀌면 한 번의 위반이다(31.8).
- skew 세 종류는 원래 신호, 나머지는 늦춘 신호를 쓴다. skew류와 `$nochange`는 한 시각의 사건을 react 영역까지 모은 뒤 `TChk::eval`에서 판정한다(같은 시각의 기준과 데이터는 위반이 아니다). `$timeskew $fullskew`는 기본이 타이머 방식: 한계가 지나면 바로 알리고 쉰다 [기억].
- 지연 정하기(`solve`, 31.9): 한계가 둘인 체크마다 `r >= d + 1 - s`, `d >= r + 1 - h`(한계가 0이면 1을 더하지 않는다)를 만족하는 가장 작은 지연을 최장 경로로 구한다. 풀리지 않으면 경고하고 절댓값이 가장 작은 음수 한계를 0으로 바꿔 다시 푼다. s+h가 0 이하면 경고하고 음수를 0으로 바꾼다.
- SDF의 TIMINGCHECK(32장): `specify.cpp`의 `Sdf::check`가 읽고 `sdfTiming`이 맞는 체크의 한계를 바꾼다. 대응표는 `SDFMAP`(SETUP은 `$setup`과 `$setuphold`, SETUPHOLD는 `$setup $hold $setuphold` 등). 에지, 조건(`condKey` 글로 비교), 비트를 적지 않은 SDF 사건은 모두와 맞고, 적었으면 같아야 한다. SDF의 `!x`는 `~x`와 같게 본다. CELLTYPE이 다른 인스턴스에는 적용하지 않는다.
- 조건 비교용 글(`condKey`): 이름은 `\이름 `, 상수는 폭·부호·비트로 적어 `1'h0`과 `1'b0`은 같고 `2'b1`과 `1'b1`은 다르다. 크기 없는 0과 1은 폭이 결과를 바꾸지 않는 자리(참·거짓, 첨자, 신호와의 바로 비교)에서만 한 비트 상수와 같다. 피연산자의 순서와 묶음은 지킨다. SDF 쪽은 `keyOf`가 Verilog 식으로 바꿔 같은 parser로 읽고(메시지는 `diag.mute`로 막는다), 계층 이름이 있으면 어느 조건과도 같지 않은 `?`를 준다.
- SDF 구문 오류: `Sdf::guard`가 알리고 그 괄호의 끝부터 계속한다. INSTANCE를 읽지 못하면 그 CELL의 항목은 적용하지 않는다. 괄호가 닫히기 전에 파일이 끝나면(`SdfEnd`) 거기서 멈춘다. Icarus는 괄호 짝을 세지 않아 뒤의 CELL까지 잃기도 한다.
- 두 한계 체크는 적힌 값(`rs rh`)과 쓰는 값(`s h`)이 따로다. `solve`가 매번 적힌 값에서 다시 시작하므로, 먼저 0으로 바뀐 음수 한계도 뒤의 SDF 값과 맞으면 되살아난다. 지연은 `$sdf_annotate` 하나를 다 읽은 뒤 한 번만 다시 푼다(`sdfTimingDone`). HOLD와 SETUP이 따로 적히면 중간 상태의 구간이 비기 때문이다.
- 지연이 바뀌면 `retime`이 전달 중인 값을 (보낸 시각 + 새 지연)으로 옮긴다. 이미 지났으면 지금 도착한다. 순서는 `Item1::seq`로 지키고, 지연이 0이어도 앞에 기다리는 값이 있으면(`TStream::waiting`) 그 뒤에 넣는다. 그래서 언제 불러도 되고 값이 뒤바뀌거나 사라지지 않는다.
- SDF 단위는 (수, 10의 지수)로 두고 `sdfScale`로 바꾼다. 1e-12/1e-9를 먼저 계산하면 35ps가 3.4999로 어긋나 반올림이 틀린다.
- 조건(31.7): 신호, `~신호`, 신호와 0·1의 비교만. x면 `==`와 `!=`만 참 [기억]. notifier(표 31-13): 0과 1은 뒤집고 x는 1로, z는 그대로.
- `-gspecify`가 없으면 체크는 만들지 않고 지연 신호만 원래 신호에 잇는다(`bindTiming`의 앞부분). 지연 신호는 드라이버가 있는 net이므로 `scanDrives`가 `noteDelayed`로 미리 알린다.

## 시각 0 (Icarus 12의 소스와 실측으로 확인, `sim.cpp`의 runSim)
1. 변수 초기값(`-g2012`)과 상수가 섞이지 않은 연속 대입을 먼저 계산한다. 기다리는 스레드가 없으므로 이벤트가 없다.
2. 값 변화만 기다리는 `always @(...)`, `always @*`가 먼저 대기에 들어간다(`ProcDef::push`). 에지 always는 아래 순서를 따른다.
3. 나머지 스레드의 순서: generate 블록 → 하위 인스턴스(배열은 번호가 작은 것부터) → 모듈 자신(소스 순서). `-g2005`의 변수 초기화는 모듈 자신의 맨 앞에서 initial처럼 이벤트를 낸다.
4. 상수가 섞인 연속 대입, 게이트, supply/tri0/tri1 net(`CaNode::late`)은 2번 뒤에 전파된다. 즉시형이면 initial이 처음 읽을 때 이미 값이 있고, 이벤트는 스레드가 한 번씩 돈 뒤에 처리된다.
- 즉시형(`CaNode::imm`, 대입 직후 같은 스레드에서 읽어도 바뀌어 있음): 단순 alias, 연결식, 산술, 비교, 축약, `!`, 변수 시프트. 큐를 거치는 것: `& | ^ ~ && || ?:`, 상수 부분 선택, 상수 시프트, 게이트, UDP.
- `always_comb`는 모든 스레드가 한 번 돈 뒤에 시작한다.

## Icarus 출력 형식
- `$finish` 뒤에도 현재 시각의 이벤트와 `$strobe`/`$monitor`는 끝까지 처리한다. 다만 그 사이 system task를 부른 스레드는 거기서 멈춘다.
- `$error` 계열: `ERROR: f.v:26: msg` 다음 줄에 `Time: <정밀도 단위 시각>  Scope: <이름>`(심각도 글자 수+2칸 들여쓰기).
- `$finish`: `g.v:11: $finish called at 6000 (1ps)`. `$finish(0)`은 출력 없음. final 블록은 그 뒤에 실행된다.
- `$readmemh` 경고: `Too many words in the file for the requested range [0:3].` 이때도 범위 안의 값은 저장한다.
- `$random`은 LRM 부록의 알고리즘이라 seed 0의 첫 값이 303379748이다.
- `$ferror`는 마지막 파일 작업의 errno다(`IoScope`, `ioErr`). 잘못된 파일 번호는 경고하고 EBADF로 둔다.
- `-g2005`의 `$urandom`은 `$dist_uniform`과 같은 식을 쓰고(Icarus와 같은 수열), SystemVerilog에서는 스레드별 난수(18.14)를 쓴다.
- `%d`는 비트 폭에 맞춘 기본 너비, `%0d`는 너비 없음. `$timeformat`이 없으면 `%t`는 너비 20.
