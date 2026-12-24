# 설계 메모

코드만 봐서는 알기 어려운 약속과 Icarus에서 실측한 동작을 적는다.

## 흐름과 파일
전처리·lexer(`preproc` `lexer`) → parser(`parser` `parser_items`, AST는 `ast.h`) → elaboration(`elab` `types`) → 바인딩(`bind_expr` `bind_sys` `bind_stmt`, 결과는 `BX`) → 실행 노드(`lower`, `nodes.h`의 `Ex`/`Lx`)와 명령 목록 `Instr` → 이벤트 커널(`sched` `net` `sim`). 출력·파일·난수는 `sys` `format`, 배열·문자열 메서드는 `methods`, 파형은 `vcd`, 미구현 기능은 `stubs`.

## 값과 식
- 4-state 부호화 (a,b): 0=(0,0), 1=(1,0), z=(0,1), x=(1,1). 64비트 이하는 `ev()`, 넓은 값은 `evw`, 실수는 `evr`, 일반 값은 `evv`/`evp`.
- `bind()`는 자기 결정 형을 주고, `lowerCtx(b,W,S)`가 더 넓은 문맥에서 다시 계산한다. `fold()`가 `isConst`와 `cv`를 정한다.
- 포트는 `Signal::alias/aLeaf/aLsb/aPart`로 합친다. lowering 때 `rootSig`로 뿌리를 찾는다.
- unpacked 배열·struct에 쓰기는 원소별로 제자리에서 한다(storeTree).

## 실행
- 영역 순서는 LRM 4.5: Active → Inactive → NBA → Observed → Reactive → Postponed. `sim.stepEnd`는 매 시각 끝($monitor, VCD), `sim.postponed`는 한 번($strobe).
- `ThreadRef`는 `gen`이 같을 때만 유효하다. 깨우거나 죽이면 gen이 늘고, Thread 객체는 재사용한다.
- 정적 이벤트 제어는 시작할 때 `registerStatic()`으로 한 번 등록하고, 동적 대기는 `DynWait`를 쓴다.
- 함수는 C 스택에서 중첩 실행되므로 1GB 스택 스레드에서 돈다. ivtest는 메모리 3GB 제한으로 돌린다.
- net 강도는 구간 `(lo+7)<<4|(hi+7)`. 모두 strong이면 단어 연산을 쓴다. gate 지연은 `CaNode::delayed`의 관성 지연.
- `SysTask::run` 반환값: 0 계속, 1 대기 후 다음 명령, 2 대기 후 같은 명령, 3 스레드 끝.
- 종료 코드: 컴파일 오류 2, `$fatal` 1, `$finish` 0. 런타임 메시지는 vvp처럼 stdout에 낸다.

## 시각 0 (Icarus 12 실측, 아직 구현 안 됨)
- 스레드 시작 순서: generate 블록 → 하위 인스턴스 → 모듈 자신의 initial/always(소스 순서).
- initial이 처음 읽을 때 이미 값이 있는 net: 상수, 변수 초기값의 alias, 연결식, UDP 초기값. 게이트와 `~ &` 같은 논리 연산의 결과는 아직 z나 x다.
- 모든 스레드가 한 번 돈 뒤 값이 있던 net도 변화 이벤트를 낸다. `wire w=1; always @(w)`가 시각 0에 한 번 깨어난다.
- 변수 초기화(`reg r=1`)는 `-g2005`에서만 이벤트를 낸다. `-g2012`에서는 내지 않는다.
- 실행 중 대입 직후 같은 스레드에서 읽을 때 이미 바뀌어 있는 것: 단순 alias, 부분 선택, 산술(+ *), ==, 축약 ^, !. 아직 안 바뀐 것: & ~ && ?: 연결식, 게이트.

## Icarus 출력 형식
- `$error` 계열: `ERROR: f.v:26: msg` 다음 줄에 `Time: <정밀도 단위 시각>  Scope: <이름>`(심각도 글자 수+2칸 들여쓰기).
- `$finish`: `g.v:11: $finish called at 6000 (1ps)`. `$finish(0)`은 출력 없음. final 블록은 그 뒤에 실행된다.
- `$readmemh` 경고: `Too many words in the file for the requested range [0:3].` 이때도 범위 안의 값은 저장한다.
- `$random`은 LRM 부록의 알고리즘이라 seed 0의 첫 값이 303379748이다.
- `%d`는 비트 폭에 맞춘 기본 너비, `%0d`는 너비 없음. `$timeformat`이 없으면 `%t`는 너비 20.
