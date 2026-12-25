// net 드라이버와 해석
#pragma once
#include "elab.h"

struct DelaySpec { Ex* d[3] = {nullptr, nullptr, nullptr}; int n = 0; Scope* sc = nullptr; bool sg[3] = {false, false, false}; DelaySpec* add = nullptr; };
struct MpDrv; struct ModPath;   // specify.cpp
struct CaTarget { Loc l; u32 off, w; Driver* drv = nullptr; Lx* lx = nullptr; MpDrv* mp = nullptr; bool two = false; };   // rhs의 [off+:w]를 l에 넣는다. lx: 위치가 바뀌는 좌변
struct CaNode : Waiter, Runnable {   // 연속 대입 하나
  // imm: 입력이 바뀌면 큐를 거치지 않고 바로 계산(alias, 연결식, 산술, 비교). late: 상수가 섞여 시각 0에 늦게 전파된다. konst: 입력이 모두 상수
  bool imm = false, late = false, konst = false, busy = false;
  Ex* rhs = nullptr; u32 w = 0; bool isInt = true, queued = false; vector<CaTarget> t; DelaySpec* dly = nullptr; Value last, pend; bool havePend = false; u64 pendId = 0; bool never = true, isIv = false, init = false; Signal* fast = nullptr; vector<Dep> deps; ModPath* mp = nullptr;
  void fire() override { if (queued || late) return; if (imm && !busy) { busy = true; run(); busy = false; return; } queued = true; sim.push(this); }
  void run() override; void drive(const u64* v); void delayed(const Value& nv); void early(); void start();
};
struct Resolver;
struct TranLink : Waiter, Runnable {   // tran 게이트나 포트로 이어진 두 net 구간
  Resolver *a, *b; u32 al, bl, w; Ex* ctl = nullptr; bool port = false, inv = false, res = false, queued = false; DelaySpec* dly = nullptr; int on = 2; int pend = -1; u64 pendId = 0;   // on: 0 꺼짐, 1 켜짐, 2 x
  void fire() override { if (!queued) { queued = true; sim.push(this); } } void run() override; int want(); int state() { return !ctl ? 1 : dly ? on : want(); }
};
struct Resolver : Waiter {   // 드라이버가 여럿인 net 한 leaf
  Signal* sig; u32 leaf; u32 w; Value* v; T kind; vector<Driver*> d; vector<Value> val; vector<u8> str;   // str: 비트별 결과 강도 (s0<<4|s1)
  bool plain = true; Value hold; vector<CaNode*> sdep; vector<struct TranLink*> trans; bool queued = false; Value ext; vector<u8> extStr; bool hasExt = false;
  void fire() override {} void update(); void compute(u64* out, vector<u8>* st, bool withExt = true);
};
void netUpdate(Driver* d, const u64* v); void countDrivers(Signal* s, u32 leaf, u32 bit, u32 cnt[3]);
bool isForced(Signal* s, u32 leaf, u32 bit, V2& under);
u8 strengthOf(T t, bool one);
void caPut(CaTarget& x, const u64* v, bool iv); V2 ivLogic(u8 x); void mpRecv(MpDrv* m, const u64* v); void mpInit(MpDrv* m); void startTiming();
