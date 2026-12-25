// net 드라이버와 해석
#pragma once
#include <cmath>
#include "elab.h"

struct DelaySpec { Ex* d[3] = {nullptr, nullptr, nullptr}; int n = 0; Scope* sc = nullptr; bool sg[3] = {false, false, false}; DelaySpec* add = nullptr; };
struct MpDrv; struct ModPath;   // specify.cpp
struct IcDrv; struct Resolver;
// 전이 번호: 01 10 0z z1 1z z0 0x x1 1x x0 xz zx. 상태 번호: 0, 1, z=2, x=3
inline constexpr u8 EDGE[4][4] = {{0, 0, 2, 6}, {1, 1, 4, 8}, {5, 3, 5, 11}, {9, 7, 10, 9}};
inline int st4(V2 v) { return (int)(v.a & 1) | (int)(v.b & 1) << 1; }   // 값의 상태 번호
struct CaTarget { Loc l; u32 off, w; Driver* drv = nullptr; Lx* lx = nullptr; MpDrv* mp = nullptr; bool two = false; };   // rhs의 [off+:w]를 l에 넣는다. lx: 위치가 바뀌는 좌변
struct CaNode : Waiter, Runnable {   // 연속 대입 하나
  // imm: 입력이 바뀌면 큐를 거치지 않고 바로 계산(alias, 연결식, 산술, 비교). late: 상수가 섞여 시각 0에 늦게 전파된다. konst: 입력이 모두 상수. ic: 포트 버퍼의 노드(rhs 없이 IcDrv::recv가 값을 옮긴다. run은 fast보다 이것을 먼저 본다)
  bool imm = false, late = false, konst = false, busy = false;
  Ex* rhs = nullptr; u32 w = 0; bool isInt = true, queued = false; vector<CaTarget> t; DelaySpec* dly = nullptr; Value last, pend; bool havePend = false; u64 pendId = 0; bool never = true, isIv = false, init = false; Signal* fast = nullptr; IcDrv* ic = nullptr; vector<Dep> deps; ModPath* mp = nullptr;
  void fire() override { if (queued || late) return; if (imm && !busy) { busy = true; run(); busy = false; return; } queued = true; sim.push(this); }
  void run() override; void drive(const u64* v); void delayed(const Value& nv); void early(); void start();
};
// 비트마다 내보낸 값(out)과 가는 중인 값(has, at, pend)을 두는 드라이버(MpDrv, IcDrv)의 예약과 도착. D는 b와 put()을 둔다. 같은 시각은 한 번만 예약한다
template <class D> struct PendDrv : Runnable {
  vector<u64> times;
  void sched(u64 at) { for (u64 x : times) if (x == at) return; times.push_back(at); sim.later(this, at - sim.now); }
  void run() override { auto* d = static_cast<D*>(this); std::erase(times, sim.now); bool ch = false; for (auto& q : d->b) if (q.has && q.at <= sim.now) { q.has = false; if (q.out != q.pend) { q.out = q.pend; ch = true; } } if (ch) d->put(); }
};
struct StrSrc { Signal* s = nullptr; u32 leaf = 0, bit = 0; };   // 강도를 읽을 net 비트
// -ginterconnect의 포트 버퍼(32.4.4): 모듈 포트 하나를 바깥 net과 합치지 않고, 비트마다 값을 강도와 함께 옮긴다(input은 밖에서 안으로, output은 안에서 밖으로).
// SDF의 INTERCONNECT와 PORT는 load 포트의 버퍼에 지연을 준다. 지연보다 짧은 펄스는 사라진다
struct IcDrv : PendDrv<IcDrv> {
  struct Src : StrSrc { Resolver* res = nullptr; };   // res: 이 비트의 강도를 따로 계산하는 resolver(finishNets가 채운다). 있으면 recv가 그 결과를 바로 읽는다
  struct Dly { u64 d[12] = {}; Symbol* from = nullptr; u32 fromBit = 0; };   // SDF가 준 전이 12개의 지연과 그 지연의 source 포트
  // in: 받은 값, out: 내보낸 값, pend: at에 내보낼 값(강도 구간 8비트). d: 지연(SDF가 주지 않았으면 없다)
  struct B { u8 in = 0x77, out = 0x77, pend = 0x77; bool has = false; u64 at = 0; Dly* d = nullptr; };
  CaNode* ca = nullptr; vector<Src> src; vector<B> b;
  void recv(); void put();
};
IcDrv* icPort(Symbol* y); bool icSameNet(Symbol* src, u32 sbit, IcDrv* d, u32 bit);   // 포트의 버퍼, source 포트의 비트가 load 비트와 같은 net인지
vector<std::pair<IcDrv*, u32>> icFed(Symbol* y, u32 bit);   // 버퍼 없이 바깥 net과 합친 포트의 비트를 받는 버퍼들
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
// $sdf_annotate가 타이밍 체크의 한계를 바꿀 때 쓴다. 읽기는 specify.cpp, 적용은 tcheck.cpp
string condKey(const ast::Expr* e, bool loose = true);
struct SdfEv { string name; bool sel = false; i64 idx = 0; u32 edge = 0; string cond; };   // 사건 하나. edge: 전이 번호의 마스크(0이면 아무 에지), cond: 조건의 condKey(비면 아무 조건)
struct SdfTchk { string kw; int line = 0; SdfEv ref, data; bool has[2] = {false, false}; double v[2] = {0, 0}; int exp = -9; string stamp, check; };   // v: 10^exp초 단위
inline double sdfScale(double v, int exp, Scope* c) { int d = exp - c->unitExp; return d < 0 ? v / std::pow(10.0, -d) : v * std::pow(10.0, d); }   // 모듈 단위로 바꾼다. 10의 음수 거듭제곱을 곱하면 35ps가 3.4999로 어긋나므로 나눈다
using SdfSay = std::function<void(int line, const char* kind, const string& msg)>;
u32 sdfEdge(const string& name); bool sdfTiming(Scope* c, const SdfTchk& k, const SdfSay& say, bool info); void sdfTimingDone(const SdfSay& say);
