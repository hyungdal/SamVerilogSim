# SamVerilogSim 구현 계획

SystemVerilog(IEEE 1800-2017) 이벤트 구동 4-state 시뮬레이터를 외부 의존성 없이 C++20으로 구현한다.

## 1. 결정 사항

| 항목 | 결정 | 이유 |
|---|---|---|
| 언어/빌드 | C++20, `make` 하나로 `build/vsim` 생성 | 의존성 0, 인계 문서의 SIM_CMD 기본값과 일치 |
| 상태 | 4-state(0/1/X/Z) 기본, `bit/int` 계열은 2-state | 인계 문서의 채점 기준 |
| 타이밍 | `#delay`, `timescale`, inertial/transport delay 지원 | 테스트 우선순위 항목 |
| specify/SDF | 1차에서는 구문만 받아들이고 무시 | Icarus 기본 동작과 동일 |
| 실행 방식 | 식은 타입별로 특화된 노드 트리, 문장은 평탄한 명령열 | 임의 지점에서 멈추고 재개하기 쉽고, 나중에 네이티브 코드 생성으로 확장 가능 |

## 2. 구조

```
소스 → preproc/lexer → parser → AST
     → elaborator (계층, 파라미터, generate, 타입, 이름 결정)
     → 실행 IR (식 노드 + 명령열)
     → kernel (region별 event queue, time wheel) → 출력 / VCD
```

핵심 설계 원칙

1. **폭/부호 결정은 2단계**: self-determined 타입을 먼저 구하고, context 폭·부호를 아래로 전파한다.
2. **64비트 이하는 레지스터 경로**(`{a,b}` 두 워드), 그 이상은 워드 배열 경로.
3. **포트는 가능하면 합친다(net collapse)**: 단순 연결은 같은 신호를 공유, inout 부분 연결은 부모 net의 뷰로 처리.
4. **변경 통지에 비트/원소 필터**를 둬서 `carry[i+1]=f(carry[i])` 류가 O(N²)이 되지 않게 한다.
5. **스케줄 영역은 LRM 4장 그대로**: Active → Inactive → NBA → Observed → Reactive → Re-NBA → Postponed.
6. **지원하지 않는 기능은 조용히 틀리지 않는다**: 반드시 오류나 경고를 낸다.

## 3. 채점 방법 (독립 평가기)

| 채점기 | 내용 | 역할 |
|---|---|---|
| `verify.sh` | `tests/`, `tests_agent/`를 Icarus 12와 출력 비교 | 매 commit 관문 |
| ivtest | Icarus 공식 회귀 테스트 | Verilog/SV 설계 기능의 외부 채점 |
| sv-tests | CHIPS Alliance의 LRM 장별 테스트 | SV 전체 범위, UVM 포함 |
| 실제 설계 | picorv32 등 | 규모와 성능 |

외부 테스트는 라이선스가 달라 저장소에 복사하지 않고 `tools/fetch_ext.sh`로 받는다.
테스트 이름이나 기대 출력을 시뮬레이터에 하드코딩하지 않는다.

## 4. 단계

| 단계 | 내용 | 완료 기준 |
|---|---|---|
| M0 | 계획, 채점기, 저장소 규칙 | 채점기가 Icarus 자신을 100%로 채점 |
| M1 | 전처리기, lexer, parser | sv-tests 구문 테스트 대부분 통과 |
| M2 | Verilog-2005 핵심: 타입, 계층, generate, 스케줄러, NBA, delay, net 해석, system task | ivtest Verilog 목록 통과율로 측정 |
| M3 | SV 설계: struct/enum/package/interface/always_*/배열 | ivtest SV 목록 |
| M4 | SV 검증: class, queue, 연관 배열, string, mailbox, process, virtual interface | sv-tests 7, 8, 9, 15장 |
| M5 | randomize/constraint, covergroup, clocking, SVA | sv-tests 14, 16, 18, 19장 |
| M6 | UVM 구동 | sv-tests의 uvm 테스트 |
| M7 | 성능 | Icarus 대비 실측 |

## 5. 위험 요소와 대응

- **레이스가 있는 테스트**: LRM이 순서를 정하지 않는 경우 Icarus와 달라질 수 있다. 소스 순서(FIFO)를 기본으로 하고, 다른 점은 기록한다.
- **Icarus가 지원하지 않는 SV 기능**: 비교 대상이 없으므로 LRM에서 유도한 기대값을 쓰는 자체 검사 테스트로 확인하고, 가능하면 Verilator와도 비교한다.
- **세션 중단**: 단계마다 commit하고 HANDOFF.md를 갱신한다.
