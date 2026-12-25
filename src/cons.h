// 제약 풀이기 (cons.cpp)와 randomize() (rand.cpp) 사이의 약속
#pragma once
#include "sys.h"

struct ConsProg;   // 바인딩한 제약 블록 하나(클래스의 constraint, 또는 randomize() with의 블록)
struct SolveVar {  // 난수 변수의 정수 자리 하나. at의 [lsb +: w]가 대상이다
  Value* at = nullptr; i64 lsb = 0; u32 w = 0; const Type* ty = nullptr; bool randc = false; RandCycle* cyc = nullptr; bool newCyc = false;   // cyc: randc의 순환 상태. newCyc: 남은 값으로는 풀 수 없어 새 순환을 시작했다
  vector<int> bits; Value out; bool solved = false;   // bits: SAT 변수(제약에 나올 때만 만든다). solved면 out이 풀이기가 정한 값
  bool pre = false;                                   // 함수의 인자라서 앞 단계에서 먼저 정했다(18.5.12). 남은 제약에는 상태다. 값은 out
};
struct SolveArr {  // 난수인 동적 배열·큐 하나. 제약이 그 size()를 쓰면 크기를 원소보다 먼저 정한다 (18.5.8.1)
  Value* at = nullptr; const Type* ty = nullptr; bool fixed = false;   // fixed: 크기를 이미 정했다(크기는 상태다)
  bool sized = false; u32 n = 0;                                        // 결과: 이번에 정한 크기
  SolveVar sz; bool pend = false, seen = false;                         // 풀이기가 쓴다. pend: 크기가 난수로 쓰였다, seen: 원소를 봤다
};
struct ConsUse { ConsProg* p; ClassObj* self; Frame* f; int rank = 0; };   // 제약 블록과 그 식을 계산할 곳. f가 없으면 self를 this로 하는 프레임을 만든다

// uses의 제약을 모두 만족하도록 vars의 값을 정한다. 1: 풀림(제약에 나온 변수만 solved), 0: 만족할 수 없음. quiet: 실패를 알리지 않는다(검사만 하는 호출)
// 2: 배열의 크기만 정했다. 부른 쪽이 sized인 배열을 n개로 맞추고(fixed로 표시) vars와 arrs를 다시 만들어 또 부른다
// tried: 크기를 정할 때 피할 조합(그 크기로는 원소를 풀 수 없었다). why: 실패한 이유를 찍지 않고 여기에 담는다
// held: 앞선 호출이 함수의 인자라서 먼저 정한 변수(18.5.12). 2를 돌려줄 때 채워 주므로, 부른 쪽은 vars를 다시 만든 뒤 그대로 넘겨 준다
typedef vector<std::pair<const Value*, u32>> SizeSet;
int solveCons(vector<SolveVar>& vars, vector<SolveArr>& arrs, const vector<ConsUse>& uses, u64* rng, SrcLoc at, bool quiet, const vector<SizeSet>* tried = nullptr, string* why = nullptr, vector<SolveVar>* held = nullptr);
void randcUsed(const RandCycle& c, const Type* t, vector<u64>& out);   // 이번 순환에서 이미 나온 값 (rand.cpp)
void randcTake(RandCycle& c, const Type* t, u64 v, bool restart);     // 풀이기가 고른 값 v를 순환에 적는다. restart: 새 순환의 첫 값이다
ConsProg* classCons(ClassType* c, Atom name);            // 클래스 c에 선언된 제약 name(본문이 없으면 null)
ConsProg* consAt(const ConsProg* p, FrameInfo* fi);      // with 절을 fi 프레임에서 계산하도록 준비한 사본
