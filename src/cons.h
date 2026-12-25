// 제약 풀이기 (cons.cpp)와 randomize() (rand.cpp) 사이의 약속
#pragma once
#include "sys.h"

struct ConsProg;   // 바인딩한 제약 블록 하나(클래스의 constraint, 또는 randomize() with의 블록)
struct SolveVar {  // 난수 변수의 정수 자리 하나. at의 [lsb +: w]가 대상이다
  Value* at = nullptr; i64 lsb = 0; u32 w = 0; const Type* ty = nullptr; bool randc = false;
  vector<int> bits; Value out; bool solved = false;   // bits: SAT 변수(제약에 나올 때만 만든다). solved면 out이 풀이기가 정한 값
};
struct ConsUse { ConsProg* p; ClassObj* self; Frame* f; };   // 제약 블록과 그 식을 계산할 곳. f가 없으면 self를 this로 하는 프레임을 만든다

// uses의 제약을 모두 만족하도록 vars의 값을 정한다. 1: 풀림(제약에 나온 변수만 solved), 0: 만족할 수 없음. quiet: 실패를 알리지 않는다(검사만 하는 호출)
int solveCons(vector<SolveVar>& vars, const vector<ConsUse>& uses, u64* rng, SrcLoc at, bool quiet);
ConsProg* classCons(ClassType* c, Atom name);            // 클래스 c에 선언된 제약 name(본문이 없으면 null)
ConsProg* consAt(const ConsProg* p, FrameInfo* fi);      // with 절을 fi 프레임에서 계산하도록 준비한 사본
