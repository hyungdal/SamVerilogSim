// 런타임 구조: 타입, 신호, 프레임, 스레드, 스케줄러, 실행 노드
#pragma once
#include <algorithm>
#include <deque>
#include "value.h"
#include "ast.h"

struct Scope; struct Symbol; struct ClassType; struct Signal; struct Frame; struct FrameInfo; struct Thread; struct Code; struct FuncInfo; struct Ex; struct Lx; struct EvCtl;

// ---------------------------------------------------------------- 타입
struct Field { Atom name; struct Type* ty; u32 off = 0; ast::Expr* init = nullptr; bool rand = false, randc = false; Scope* scope = nullptr; SrcLoc loc; };
struct EnumMem { Atom name; Value v; };
struct Type {
  enum K : u8 { Int, Enum, PStruct, PArray, Real, ShortReal, Str, Chandle, Event, Void, Fixed, Dyn, Queue, Assoc, Struct, Class, VIf, Null, Untyped, CoverG, IfInst } k = Int;
  bool sg = false, four = true, isUnion = false, atom = false, tagged = false;   // atom: int, byte 같은 고정 폭 타입
  u32 w = 1; T kw = T::Eof;
  i64 l = 0, r = 0;                       // PArray/Fixed 범위
  Type* el = nullptr;                     // 원소, Enum의 기본 타입
  Type* key = nullptr; i64 maxSize = -1;  // Assoc 키(null이면 [*]), Queue 한계
  vector<Field> f; vector<EnumMem> en;
  ClassType* cls = nullptr; ast::ModuleDecl* ifc = nullptr; Atom modport = nullptr; Scope* ifScope = nullptr;
  Atom name = nullptr;                    // typedef 이름(표시용)
  u32 leaves = 1;                         // 고정 집합체를 폈을 때 원소 수
  bool bits() const { return k <= PArray; }
  bool isReal() const { return k == Real || k == ShortReal; }
  bool handle() const { return k == Class || k == VIf || k == Null || k == Event || k == Chandle || k == CoverG; }
  bool aggr() const { return k >= Fixed && k <= Struct; }
  bool array() const { return k >= Fixed && k <= Assoc; }
  u32 count() const { return (u32)((l > r ? l - r : r - l) + 1); }
  i64 idx(i64 i) const { return l > r ? i - r : r - i; }        // 비트 오프셋(PArray)
  i64 pos(i64 i) const { return l <= r ? i - l : l - i; }       // Fixed 저장 위치(왼쪽부터)
};
Type* tyBits(u32 w, bool sg, bool four);     // logic [w-1:0] 계열(캐시됨)
extern Type *tyInt, *tyInteger, *tyReal, *tyShortReal, *tyString, *tyVoid, *tyEvent, *tyChandle, *tyNull, *tyBit, *tyLogic, *tyTime, *tyByte, *tyUntyped, *tyLongint, *tyShortint;
Type* tyArr(Type::K k, Type* el, i64 l = 0, i64 r = 0, Type* key = nullptr, i64 maxSize = -1);
bool tyEquiv(const Type* a, const Type* b);  // 구조가 같은지
string tyName(const Type* t); string tyKey(const Type* t);
Value defVal(const Type* t);                 // 변수의 기본 초기값
Value defValZ(const Type* t);                // net의 기본값(z)

// ---------------------------------------------------------------- 신호와 통지
struct Waiter { virtual void fire() = 0; virtual ~Waiter() {} };
enum : u8 { E_ANY = 0, E_POS = 1, E_NEG = 2, E_BOTH = 3 };
struct Sens { Waiter* w; u64 mask; u32 l0, l1; i32 lo, hi; u8 edge; };
struct WaitList { vector<Waiter*> w; };     // 객체/컨테이너 단위 대기
void wakeAll(WaitList* l);

struct Resolver;   // 다중 드라이버 net
struct ForceInfo;
enum : u32 { SF_FORCE = 1, SF_SAMPLE = 2, SF_VCD = 4, SF_NET = 8, SF_CONST = 16 };
struct Signal {
  Value v; vector<Sens> sens; u32 flags = 0; u32 holes = 0;
  const Type* ty = nullptr; Symbol* sym = nullptr;
  ForceInfo* force = nullptr; Value* pre = nullptr; u64 preTime = ~0ull;   // pre: 이 시각 시작 시점의 값
  struct VcdVar* vcd = nullptr; vector<struct NetLeaf>* net = nullptr; T netKind = T::Eof;
  struct DriveRec { u32 leaf; i64 lsb; u32 w; }; 
  // 포트 연결로 다른 신호의 일부가 된 경우
  Signal* alias = nullptr; u32 aLeaf = 0; i64 aLsb = 0; bool aPart = false;
  vector<DriveRec> drives; bool procDriven = false; bool contDriven = false;
};
void notifySlow(Signal* s, u32 leaf, u64 ch, V2 old, V2 nw);
void sigSlowSet(Signal* s, V2 nv);
inline bool edgeHit(const Sens& e, V2 o, V2 n) {
  u32 k = e.lo; int ob = (o.a >> k & 1) | (o.b >> k & 1) << 1, nb = (n.a >> k & 1) | (n.b >> k & 1) << 1;
  if (ob == nb) return false;
  bool pos = (ob == 0) || (nb == 1), neg = (ob == 1) || (nb == 0);   // 0->*, *->1 / 1->*, *->0
  if (ob >= 2 && nb >= 2) pos = neg = false;
  return ((e.edge & E_POS) && pos) || ((e.edge & E_NEG) && neg);
}
inline void notify(Signal* s, u32 leaf, u64 ch, V2 old, V2 nw) {
  for (size_t i = 0, n = s->sens.size(); i < n; i++) {
    const Sens& e = s->sens[i];
    if (!(e.mask & ch) || leaf < e.l0 || leaf > e.l1 || !e.w) continue;
    if (e.edge && !edgeHit(e, old, nw)) continue;
    e.w->fire();
  }
}
inline void setSig(Signal* s, V2 nv) {   // 64비트 이하 신호 전체 쓰기
  if (s->flags & ~(SF_NET | SF_CONST)) { sigSlowSet(s, nv); return; }
  V2 o{s->v.a, s->v.b}; u64 ch = (o.a ^ nv.a) | (o.b ^ nv.b);
  if (!ch) return;
  s->v.a = nv.a; s->v.b = nv.b; notify(s, 0, ch, o, nv);
}

// 값이 저장되는 위치
struct Loc {   // cw != 0이면 [clo +: cw] 밖의 비트는 버린다
  i64 clo = 0; u32 cw = 0;
  Value* v = nullptr; i64 lsb = 0; u32 w = 0; bool part = false;   // v가 null이면 쓰기는 버려진다
  Signal* sig = nullptr; u32 leaf = 0; WaitList** wl = nullptr; Obj* hold = nullptr;
  bool dyn = false;   // 동적 배열/큐/연관 배열의 원소: 부분 감도를 따질 수 없다
  const struct QMiss* miss = nullptr;   // 큐의 범위 밖 색인: 쓰는 쪽이 버린 값을 담아 경고한다
  Value* utag = nullptr; u32 un = 0;    // unpacked union의 멤버: 저장할 때 지금 멤버의 번호를 un으로 바꾼다
};
void storeInt(const Loc& l, const u64* words, u32 w);       // Int 값(워드 배열)
void storeV2(const Loc& l, V2 v, u32 w);
void storeVal(const Loc& l, Value&& v);                     // 종류에 맞게 저장
void loadVal(const Loc& l, Value& out);
void touch(const Loc& l);                                   // 컨테이너가 바뀌었음을 알림

// ---------------------------------------------------------------- 프레임
struct Frame { u32 ref; u32 n; Frame* up; struct ClassObj* self; FrameInfo* fi; WaitList* waiters; Value s[1]; };
struct FrameInfo { FrameInfo* up = nullptr; u32 n = 0; vector<Value> init; vector<Frame*> pool; };
Frame* newFrame(FrameInfo* fi, Frame* up, struct ClassObj* self);
void freeFrame(Frame* f);
inline void retain(Frame* f) { if (f) f->ref++; }
inline void release(Frame* f) { if (f && --f->ref == 0) freeFrame(f); }

// ---------------------------------------------------------------- 실행 노드
struct Ex {   // 식
  u32 w = 0; bool sg = false, two = false;          // two: 결과에 x/z가 없음이 보장됨
  bool ownW = false;                                // w가 계산 폭이라 확장할 때 바꾸면 안 되는 노드
  virtual V2 ev(Frame* f);                          // Int, w<=64
  virtual void evw(Frame* f, u64* d);               // Int, 모든 폭
  virtual double evr(Frame* f);                     // 실수
  virtual void evv(Frame* f, Value& out);           // 모든 종류
  virtual const Value* evp(Frame* f, Value& tmp) { evv(f, tmp); return &tmp; }   // 복사 없는 접근
  virtual ~Ex() {}
};
using Bits = vector<u8>;   // MSB 먼저, 원소는 0,1,2(z),3(x)
void packBits(const Value& v, const Type* t, Bits& o); void unpackBits(const Bits& b, size_t& pos, const Type* t, Value& o, bool rest); void bitsToWords(const Bits& b, u32 w, u64* d);
struct RefObj : Obj { Loc l; Value holdV; const Type* ty = nullptr; };   // ref 인자
extern Loc* gLhs;                         // 복합 대입에서 평가 중인 좌변
Value* subValue(Signal* s, u32 leaf, const Type* t);
struct IdxEv { Ex* e = nullptr; bool sg = false; u32 w = 0; bool get(Frame* f, i64& o) const; };
inline void setInt(Value& o, u32 w, V2 v) { if (o.k == VK::Int && o.w == w) { o.a = v.a; o.b = v.b; } else { o.clear(); o.k = VK::Int; o.w = w; o.a = v.a; o.b = v.b; } }
AKey mkKey(const Value& v, const Type* kt); Value keyVal(const AKey& k, const Type* t);
struct Lx { virtual void loc(Frame* f, Loc& l) = 0; virtual ~Lx() {} };   // 좌변

struct Runnable { virtual void run() = 0; virtual ~Runnable() {} };

// 이벤트 대기 정보. 정적 코드에서는 한 번 등록해 두고 계속 쓴다.
struct Dep { Signal* sig = nullptr; u32 l0 = 0, l1 = 0; i32 lo = 0, hi = -1; Lx* lx = nullptr; Ex* obj = nullptr; };  // lx/obj: 실행 시점에 결정

struct EvItem : Waiter { struct EvCtl* c = nullptr; u8 edge = 0; Ex* e = nullptr; Ex* iff = nullptr; bool isEvent = false, simple = false; vector<Dep> deps; Value last; void fire() override; bool hit(Frame* f, Value& last); };

enum class Op : u8 {
  Nop, End, Jmp, JF, JT, AsgSig, AsgSig64, Asg, AsgOp, AsgVal, AsgMulti, NbaSig64, Nba, NbaMulti, Eval, Delay, WaitEv, WaitDeps, WaitTrig, Call, CallRet, Ret, Sys,
  Fork, ForkEnd, WaitFork, DisableFork, Disable, PushFrame, PopFrame, InitSlot, InitSlots, Case, Trigger, NbTrigger, PAssign, Deassign, Force, Release,
  RepInit, RepTest, Func, Hold, AsgLoc, UniqueFail, RandSeq
};
struct Instr { Op op; u8 fl = 0; u32 w = 0; i32 t = 0, t2 = 0; Ex* e = nullptr; Ex* e2 = nullptr; Lx* l = nullptr; void* p = nullptr; SrcLoc loc; };
struct BlockRange { const void* key; u32 start, end; FrameInfo* fi; };
struct Code { vector<Instr> i; vector<BlockRange> blocks; FrameInfo* fi = nullptr; Scope* scope = nullptr; string name; };

struct CallRec { Code* c; u32 pc; Frame* f; FuncInfo* fn; };
struct Exec { Code* c = nullptr; u32 pc = 0; Frame* f = nullptr; vector<CallRec> calls; Frame* ret = nullptr; };
enum class TS : u8 { Ready, Running, Waiting, Suspended, Finished, Killed };
struct ForkRec { int left; struct Thread* parent; u32 gen; int refs; };
struct Thread {
  Exec x; u32 gen = 0; TS st = TS::Ready; u8 region = 0; bool isFinal = false;
  Thread* parent = nullptr; Thread *firstChild = nullptr, *nextSib = nullptr, *prevSib = nullptr; int nChild = 0;
  ForkRec* fork = nullptr; bool waitFork = false; struct ProcObj* proc = nullptr;
  Thread *allNext = nullptr, *allPrev = nullptr; struct DynWait* dyn = nullptr; Scope* scope = nullptr; bool adopted = false; u32 startPc = 0; Code* startCode = nullptr;
  u64 rng = 0; bool rngInit = false, susp = false, pendingWake = false; u32 waitPc = 0;
};
struct ThreadRef { Thread* t = nullptr; u32 gen = 0; bool ok() const { return t->gen == gen; } };

struct EvCtl : Waiter {   // @(...) 하나. deps는 값이 바뀌면 무조건 깨우는 목록(@*, wait)
  vector<EvItem*> items; vector<Dep> deps; vector<ThreadRef> waiting; bool isStatic = true, registered = false, onlyEvent = false; SrcLoc loc;
  void fire() override; void registerStatic();
};
struct ForkInfo { struct Br { u32 pc; FrameInfo* fi; }; vector<Br> br; T kind; };
struct CaseInfo { T kind; Ex* e = nullptr; u32 w = 0; struct It { Ex* e; V2 c; bool isConst; int target; }; vector<It> it; int dflt = 0; std::unordered_map<u64, int> tab; vector<int> dense; bool useTab = false; };
struct MultiAsg { struct P { Lx* l; u32 off, w; bool two = false; }; vector<P> p; };   // two: 2-state 대상이라 x와 z를 0으로 바꾼다
inline void toTwo(u64* t, u32 w) { u32 n = (w + 63) / 64; for (u32 i = 0; i < n; i++) { t[i] &= ~t[n + i]; t[n + i] = 0; } }
struct SysTask { SrcLoc loc; Scope* sc = nullptr; virtual int run(Frame* f, Thread* t) = 0; virtual ~SysTask() {} };   // 0 계속, 1 대기(재개 시 다음 명령), 2 대기(재개 시 다시 실행), 3 스레드 종료
struct ForceStmt;
struct DisableTgt { Scope* block = nullptr; FuncInfo* fn = nullptr; };
struct DynWait : Waiter {   // 동적 등록된 대기
  EvCtl* ctl = nullptr; ThreadRef t; Frame* f = nullptr; vector<Signal*> sigs; vector<WaitList**> lists; vector<Value> holds; vector<Frame*> frames; vector<Value> last; vector<u64> cnt; bool dead = false;
  void fire() override; void detach();
};

// ---------------------------------------------------------------- 클래스 객체 등
enum : u8 { OT_CLASS = 1, OT_EVENT, OT_MAILBOX, OT_SEMAPHORE, OT_PROCESS, OT_SCOPE, OT_COVER, OT_OTHER };
struct RandCycle { vector<u64> perm; size_t pos = 0; std::unordered_set<u64> used; };   // randc 변수 하나가 이번 순환에서 지나온 값
struct RandState { std::map<string, bool> mode; std::map<Atom, bool> cons; std::map<string, RandCycle> cyc; };   // rand_mode(변수나 원소의 경로 -> 켜짐), constraint_mode(이름 -> 켜짐), randc 순환
struct ClassObj : Obj { ClassType* cls; vector<Value> p; RandState* rs = nullptr; void* native = nullptr; u64 id = 0; u64 rng = 0; ~ClassObj(); };   // rng: 객체의 난수 상태 (18.14.3)
struct EventObj : Obj { vector<ThreadRef> waiting; u64 trigTime = ~0ull, count = 0; };
struct ProcObj : Obj { Thread* t = nullptr; vector<ThreadRef> waiting; TS last = TS::Running; u64 rng = 0; Value obj; };   // obj: process 객체. 스레드가 끝나면 놓는다
ClassObj* newObj(ClassType* c); void killSelf();

struct ArgInfo { Atom name; Type* ty; ast::Dir dir; Symbol* sym; ast::Expr* init; };
struct FuncInfo {
  Atom name; Scope* scope = nullptr; ast::FuncDecl* decl = nullptr; Type* ret = nullptr; vector<ArgInfo> args; bool isTask = false, automatic_ = false, isStatic = false, isVirtual = false, sigDone = false, compiling = false, compiled = false;
  Code* code = nullptr; FrameInfo* fi = nullptr; ClassType* cls = nullptr; Symbol* retSym = nullptr; Scope* body = nullptr; vector<struct BX*> reads; int vidx = -1; bool isCtor = false, inFlight = false; ast::Expr* hier = nullptr; int depth = 0;
  void (*native)(struct Thread*, Frame*, Value*) = nullptr;   // 내장/DPI 함수
};

// ---------------------------------------------------------------- 스케줄러
struct QItem { void* p; u32 gen; bool isT; };   // isT: Thread(gen이 같을 때만 실행), 아니면 Runnable
struct Queue { vector<QItem> v; size_t h = 0; bool empty() const { return h == v.size(); } void push(QItem q) { v.push_back(q); } QItem pop() { QItem q = v[h++]; if (h == v.size()) { v.clear(); h = 0; } return q; } void take(Queue& o) { if (empty()) { v.clear(); h = 0; v.swap(o.v); std::swap(h, o.h); } else { v.insert(v.end(), o.v.begin() + (long)o.h, o.v.end()); o.v.clear(); o.h = 0; } } };
struct NbaBig { Loc l; Value v; };
struct NbaRec { Signal* s; V2 v; NbaBig* big; };   // big이 없으면 64비트 이하 신호 전체
struct Slot { u64 t = 0; Queue active, inactive, react; vector<NbaRec> nba, renba; vector<std::function<void()>> fns, nbaFns; };
struct Sim {
  u64 now = 0; int prec = 0; bool finished = false, halt = false, stopReq = false, started = false; u32 afterFinish = 0; int exitCode = 0, errors = 0; u64 deltas = 0;
  Queue active, inactive, react, reinact; vector<NbaRec> nba, renba, nbaRun; vector<std::function<void()>> nbaFns, observed, postponed, reNbaFns, stepEnd;   // stepEnd: 매 시각 끝에 도는 일
  std::map<u64, Slot*> wheel; Slot* lastSlot = nullptr; vector<Slot*> slotPool; Thread* cur = nullptr; Thread* all = nullptr;
  int region = 0;      // 0: active 계열, 1: reactive 계열
  Slot* at(u64 t); void runAll(); void runSlot(); void drain(Queue& q); void applyNba(vector<NbaRec>& q); void finish(int code);
  vector<Thread*> threadPool; vector<NbaBig*> bigPool; u64 stInstr = 0, stEvents = 0, stNba = 0; int depth = 0;
  void push(Runnable* r) { active.push({r, 0, false}); } void later(Runnable* r, u64 delay); NbaBig* big();
};
extern Sim sim;
Thread* newThread(Code* c, u32 pc, Frame* f, Thread* parent); void killThread(Thread* t); void threadDone(Thread* t, TS how); bool wake(ThreadRef r); void killTree(Thread* t, bool self); void startThread(Thread* t);
void callFunction(FuncInfo* fn, Frame* f);     // 함수 본문을 끝까지 실행
void waitRef(vector<ThreadRef>& v, Thread* t);
void triggerEvent(EventObj* e);
void addSens(Signal* s, const Sens& e); void addDep(const Dep& d, Waiter* w, u8 edge = 0); void delSens(Signal* s, Waiter* w); void notifyAny(Signal* s, u32 leaf); void sigPre(Signal* s); void vcdMark(Signal* s); const Value& sampledVal(Signal* s);
extern u32 gOob;   // 제약의 상태 식이 범위 밖 원소(인덱스의 x 포함)를 읽은 횟수. 제약 풀이기가 계산 앞뒤로 견준다(ElemEx::chk)
struct NullSoft {}; extern bool gSoft, gNoMake;   // gSoft: null 접근을 예외로 알린다. gNoMake: 연관 배열의 없는 원소를 좌변으로 짚어도 만들지 않는다(제약 풀이기가 자리만 알아볼 때)
[[noreturn]] void rtFatal(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void rtError(SrcLoc l, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void qWarn(SrcLoc l, const string& s); string qType(const Type* t, bool wide); string qVal(const Value& v); void missWarn(const Loc& l, const Value* v);
void rtWarn(SrcLoc l, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
u64 scaleDelay(const Value& v, bool sg, Scope* sc);   // 스코프 시간 단위 -> 전역 tick
string hierName(const Scope* s);
