# src/ 파일별 역할

시뮬레이터 본체(C++20). 흐름은 전처리 → 토큰 → 구문 트리(AST) → 계층 생성 → 이름·타입 결정(BX) → 실행 노드(Ex/Lx) → 스케줄러다. 설계 설명은 docs/DESIGN.md에 있다.
줄이 매우 길어서 줄 단위 편집이 어렵다. 고칠 때는 `tools/multiedit.py`(정확한 문자열 치환)를 쓴다. 파일을 더하거나 역할을 바꾸면 이 목록도 고친다.

## 공통
- `common.h`, `common.cpp`: 문자열 인터닝(Atom), 소스 위치, 오류·경고 출력(errorAt, warnAt, fatalAt), `strf`.
- `value.h`, `value.cpp`: 런타임 값. 4-state 벡터, 실수, 문자열, 핸들, 집합체와 그 산술(여러 워드 나눗셈 포함).
- `main.cpp`: 명령행 처리(Icarus와 같은 꼴의 옵션: `-g...`, `-D`, `-I`, `-s`, `+define+` 등)와 전체 흐름.

## 앞단: 소스 → 구문 트리
- `preproc.cpp`: 전처리기. `` `define ``, `` `include ``, `` `ifdef `` 계열을 처리하고 나머지 지시어는 lexer로 넘긴다.
- `token.h`: 토큰 종류와 키워드 정의.
- `lexer.cpp`: 전처리된 텍스트를 토큰열로 바꾼다.
- `ast.h`: 구문 트리. 파서가 만들고 elaborator는 읽기만 한다(인스턴스끼리 공유).
- `parser.h`: Parser 선언과 randsequence 구문 구조.
- `parser.cpp`: 재귀 하강 파서 중 식, 타입, 문장.
- `parser_items.cpp`: 파서 중 모듈, 클래스, 제약 블록, 어서션, 커버리지, specify.

## elaboration: 구문 트리 → 실행 노드
- `elab.h`: elaboration 전체의 선언(Scope, Symbol, BX, Elab).
- `elab.cpp`: 설계 계층 생성. 모듈·인터페이스·패키지, generate, 포트 연결.
- `types.cpp`: 타입 생성과 비교, 이름 탐색, 심볼 해석.
- `bind_expr.cpp`: 식의 이름과 타입 결정(AST → BX).
- `bind_sys.cpp`: 시스템 함수와 내장 메서드의 이름과 타입 결정.
- `bind_stmt.cpp`: 문장을 명령열로 바꾼다. 이벤트 제어, 함수·프로세스 코드 생성.
- `lower.cpp`: BX를 실행 노드(Ex, Lx)로 바꾸고 감도 목록을 계산한다.
- `class.cpp`: 클래스(8장). 특수화, 상속과 멤버 배치, 가상 함수표, 생성자, 객체 생성.
- `pattern.cpp`: union의 저장과 읽기(7.3), tagged 식(11.9), 패턴 매칭(12.6).
- `stubs.cpp`: 아직 구현하지 않은 기능을 오류로 알리는 자리.

## 런타임
- `rt.h`: 런타임 구조. 타입, 신호와 통지, 프레임, 스레드, 스케줄러, 실행 노드의 기반.
- `nodes.h`: 식 실행 노드 모음.
- `methods.cpp`: 내장 메서드(문자열, enum, 배열)와 집합체 노드.
- `sched.cpp`: 신호 쓰기와 통지, 스레드, 명령 실행, 시각 진행.
- `sim.h`, `sim.cpp`: 전체 실행(`simulate`). elaboration → 시각 0 준비 → 시뮬레이션 → 마무리.
- `net.h`, `net.cpp`: 연속 대입, 게이트, UDP, 다중 드라이버 net, 강도, 지연, `-ginterconnect`의 포트 버퍼.
- `specify.cpp`: specify 블록의 모듈 경로 지연(30장)과 `$sdf_annotate`(32장). `-gspecify`일 때만 동작한다.
- `tcheck.cpp`: 타이밍 체크와 notifier, 음수 한계를 위한 지연 신호(31장).
- `sys.h`, `sys.cpp`: system task와 system function. 출력, 파일, 형식 문자열.
- `format.cpp`: `$display` 계열의 형식 처리.
- `vcd.cpp`: VCD 파형 출력.
- `std.cpp`: 내장 package std. mailbox(15.4), semaphore(15.3), process(9.7).

## 난수화와 제약 (18장)
- `rand.cpp`: rand/randc 변수, `randomize()`, `std::randomize()`, `rand_mode()`, `constraint_mode()`, 객체의 난수 상태. 배열 크기 제약의 재시도(`solveAll`)도 여기 있다.
- `randseq.cpp`: randsequence(18.17). 생성 규칙 하나가 서브루틴 하나다.
- `cons.h`: 제약 풀이기와 `randomize()` 사이의 약속(SolveVar, SolveArr, ConsUse, `solveCons`).
- `cons.cpp`: 제약 풀이기(18.5, 18.7). 제약을 묶고(ConsProg), 호출마다 비트 단위 CNF로 바꿔 SAT로 푼다. `sum() with (item - 1)`처럼 항이 원소의 식인 합은 원소의 합과 상수로 나눠 편다(`reduce`의 `go`. 난수 없는 조건의 갈래가 모두 원소의 식이면 계수가 같은 갈래를 한 트리로 모은다: `Grp`). 지난 호출의 기록을 제약 블록별로 둔다(`Memo`). 큰 합은 마디의 구간을 절로 넣고 마디를 원소보다 먼저 굳힌다(`prepTree`, `nodeFirst`. 합의 값이 열려 있으면 그 값부터 고른다: `rootFirst`. 폭에서 잘려 도는 합은 트리를 잘리지 않는 폭으로 만들어 넘친 횟수부터 고른다: `lateSums`의 WT, `nwrap`. 원소의 값 집합에 빈 곳이 있으면 마디마다 나올 수 있는 합의 집합을 구해 그 안에서 고른다: `termSet`, `sumSet`, `notIn`, `candOf`. solve-before가 있으면 먼저 정할 변수를 앞으로 모아 다 정한 뒤부터 마디를 굳힌다: `heads`. 한 배열에 합이 여럿 걸려 자리가 맞는 트리는 묶어서 같은 자리 마디의 차의 구간을 절로 넣고 함께 내려간다: `bundle`, `aligned`, `leOff`, `nodeFirstMany`. 항의 윗자리가 열린 큰 합은 펼 때 결과 자리만 두고 절을 다 넣은 뒤 항의 범위만큼 좁은 폭으로 트리를 만든다: `lateSums`, `fold`의 `nar`). `a - b + c - d + …`처럼 뺄셈이 낀 긴 식은 더하는 항과 빼는 항을 따로 묶어 트리 둘의 차로 두고, 그 안의 `sum()`은 항들을 그 트리에 넣는다(`plusTerms`, `ctx`, `flatOut`). `product()`는 곱셈 트리를 값의 범위만큼 좁게 만들고(`lateProds`), 마디마다 나올 수 있는 값과 조합의 수를 셈으로 구해 뿌리부터 인수를 뽑아 굳힌다(`prodFirst`. 막다른 길이면 `solveCons`가 끄고 다시 푼다). 상수와의 견주기는 보조 변수 없이 절로 건다(`leK`). 값을 고를 때 전파만으로 본 범위에서 후보를 뽑아 충돌이 없으면 풀지 않고 굳히고, 확인은 끝에 한 번 한다(`span`, `passes`, `fresh`. 실패하면 `solveCons`가 미루지 않고 다시 푼다). 엄격한 견주기의 사슬은 굳은 이웃 사이에 남은 원소 수만큼 그 범위를 좁힌다(`ltc`, `orderGraph`, `tighten`). unique와 합의 정렬된 쪽(`sortedView`)은 합이 굳어 있으면 값을 셈으로 뽑아 결정 방향으로 주고 한 번에 푼다(`guide`, `walkVals`, `settle`, `permCand`).
- `sat.h`, `sat.cpp`: 제약 풀이기가 쓰는 CDCL SAT 풀이기. 받은 절의 순서를 기록해 같은 순서가 다시 오면 상태를 되살린다(`Tape`, `begin`, `commit`). 전파만으로 값의 한계를 구하는 `probe`, 후보 값이 전파에서 충돌하는지만 보는 `fits`, 리터럴을 하나씩 넣었다 빼는 `tryLit`/`undo`, 굳힌 뒤 묶음을 다시 나누는 `split`(걸친 배운 절은 지운다)도 여기 있다.
