# tools/ 파일별 역할

채점과 개발을 돕는 스크립트. 모두 저장소 맨 위에서 실행한다. 채점기는 약화시키거나 지우지 않는다(맨 위 CLAUDE.md).

- `fetch_ext.sh`: 외부 채점용 테스트(Icarus의 ivtest, sv-tests)를 `ext/`에 받는다. `ext/`는 저장소에 넣지 않는다.
- `score.sh`: 빌드한 뒤 ivtest(vlg, sv, vvp), sv-tests, `verify.sh`를 한꺼번에 채점하고 새로 깨진 테스트를 보여 준다. 로그는 `build/score/`.
- `run_ivtest.py`: ivtest로 채점한다. 결과를 `build/ivtest-<목록>.txt`에 남기고 직전 결과와 비교한다.
- `run_svtests.py`: sv-tests로 채점한다. 판정 기준은 원본 runner와 같다. 결과는 `build/svtests.txt`.
- `run_tchk.py`: 타이밍 체크를 Icarus의 VPI 테스트로 확인한다(`run_ivtest.py`가 채점하지 않는 것).
- `cmp_ivtest.sh`: ivtest 테스트 하나를 vsim과 Icarus로 돌려 출력 차이를 보여 준다.
- `why.py`: ivtest 실패의 첫 오류나 gold와의 diff를 한 번에 보여 준다.
- `fuzz_cons.py`: 제약 풀이기 퍼저. 무작위 제약을 만들어 풀이기의 결과를 전수 탐색과 견주는 테스트를 출력한다. `--arr`는 배열 제약(foreach, 크기, 난수 인덱스, 연관 배열의 난수 인덱스, 축약 메서드, unique)용, `--soft`는 soft 우선순위와 disable soft, dist, solve-before용, `--fn`은 난수 인자의 함수 호출용이다. `--uq`는 unique인 배열과 그 원소를 모두 더한 합용이다(조건 아래의 unique, 부호, with 절, 손으로 쓴 덧셈. 원소 4~6개). `--pair`는 한 배열에 걸린 여러 합용이다(자리 조건이 붙은 합과 전체의 합, 손으로 쓴 덧셈. 원소 4~6개. 검증용 빌드로 돌려야 그 길을 탄다. `--sb`를 함께 주면 합에 solve-before를 한두 개 붙인다: 앞쪽이 다른 변수, 원소 하나, 배열 전체. 순환은 만들지 않는다. `--aff`를 함께 주면 합의 항을 원소의 식으로 쓴다: `item - 1`, `3 - item`, `2 * item + 1`, `item - item.index`, 두 갈래가 모두 원소의 식인 조건(`item.index < 2 ? item - 1 : -item`, 세 갈래) 등). 난수 지수의 `**`는 모든 모드의 식에 섞여 나온다(`power`). 항이 넷 이상인 덧셈(왼쪽으로, 오른쪽으로, 섞어서 이은 것)도 모든 모드에 나온다(`expr`의 `k == 19`, 세션 23). `--pair --prod`는 합 대신 곱(`product()`)을 건다. `--pair --sub`는 합 대신 뺄셈이 낀 긴 식을 건다(번갈아 더하고 빼기, 괄호 안의 뺄셈, 단항 -, 제 폭에서 잘려 도는 차, 식 안의 `sum()`).
- `fuzz_all.sh`: `fuzz_cons.py`의 모든 모드(기본, `--x`, `--fn`, `--arr`, `--soft`, `--uq`, `--pair`, `--pair --sb`, `--pair --aff`, `--pair --prod`, `--pair --sub`)를 정해진 시드로 한 번에 돌린다. 인자로 검증용 빌드를 줄 수 있다. 모든 줄이 `fails=0 … warn=0`이어야 한다.
- `cputime.sh`: 파일마다 여러 번 돌려 가장 짧은 사용자 CPU 시간을 찍는다(속도를 견줄 때. `bc`가 필요하다).
- `multiedit.py`: 여러 파일의 정확한 문자열 치환을 한 번에 적용한다. 줄이 긴 `src/`를 고칠 때 쓴다.
