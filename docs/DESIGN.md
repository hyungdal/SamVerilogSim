# 설계 메모

코드만 봐서는 알기 어려운 약속과 Icarus에서 실측한 동작을 적는다.

## 흐름과 파일
전처리·lexer(`preproc` `lexer`) → parser(`parser` `parser_items`, AST는 `ast.h`) → elaboration(`elab` `types`) → 바인딩(`bind_expr` `bind_sys` `bind_stmt`, 결과는 `BX`) → 실행 노드(`lower`, `nodes.h`의 `Ex`/`Lx`)와 명령 목록 `Instr` → 이벤트 커널(`sched` `net` `sim`). 출력·파일·난수는 `sys` `format`, 배열·문자열 메서드는 `methods`, 파형은 `vcd`, 모듈 경로 지연과 SDF는 `specify`, 클래스는 `class`, 내장 package std는 `std`, union과 패턴 매칭은 `pattern`, randsequence는 `randseq`, 미구현 기능은 `stubs`.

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

## 경로 지연과 포트 (`-gspecify`)
- 경로 지연은 출력 포트 신호의 드라이버(`CaTarget::mp` → `MpDrv`)에 걸린다. 비트마다 새 값의 도착 시각을 `ModPath::at`이 정한다: 가장 최근에 바뀐 입력들의 경로 중 조건이 참인 것의 최소 지연. `ifnone`은 같은 (입력, 출력)의 조건 경로가 모두 거짓일 때만 쓴다. 지연보다 짧은 펄스는 없앤다.
- 입력 변화 시각은 `watch`가 sens 목록 맨 앞에서 기록한다. 경로가 있는 출력 포트는 부모 net과 합치지 않고 `TranLink(port)`나 연속 대입으로 잇는다.
- 안에서 구동하는 input 포트와, 안에서 구동하지 않으면서 폭이 다른 output 포트는 inout으로 바꾸고 경고한다(23.3.3.1). 폭이 다른 output은 `assignConv`로 확장한다.
- tranif의 지연은 `TranLink::dly`, 스위치가 읽는 net의 강도만 바뀌어도 `Resolver::sdep`이 스위치를 다시 계산한다.
- `a <= @(ev) b`는 fork한 스레드가 문장이 실행되는 자리에서 바로 기다리기 시작하고(`Op::Fork`의 fl 2), 이벤트가 나면 NBA 영역에 대입을 예약한다.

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
