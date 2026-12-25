// 타이밍 체크와 notifier, 음수 한계를 위한 지연 신호(IEEE 1800-2017 31장). 체크는 -gspecify일 때만 돈다
#include <cmath>
#include <deque>
#include <set>
#include "net.h"
#include "sys.h"
using namespace ast;

namespace {
// 전이 번호 = 이전*3 + 다음. 상태는 0, 1, x=2이고 z는 x로 본다(31.5)
enum : u32 { M_POS = 1u << 1 | 1u << 2 | 1u << 7, M_NEG = 1u << 3 | 1u << 5 | 1u << 6, M_ANY = ~0u };   // M_ANY: 값이 바뀌기만 하면 사건
int st3(V2 v) { return v.b & 1 ? 2 : (int)(v.a & 1); }
bool hit(u32 mask, V2 o, V2 n) { return mask == M_ANY || (st3(o) != st3(n) && (mask >> (st3(o) * 3 + st3(n)) & 1)); }   // 벡터의 에지는 LSB로 본다
u32 opposite(u32 m) { u32 r = 0; auto flip = [](int s) { return s == 2 ? 2 : 1 - s; }; for (int o = 0; o < 3; o++) for (int n = 0; n < 3; n++) if (m >> (o * 3 + n) & 1) r |= 1u << (flip(o) * 3 + flip(n)); return r; }

struct TCond {   // &&& 뒤의 조건(31.7)
  Ex* e = nullptr; T op = T::Eof; bool val = true;
  bool ok() const {
    if (!e) return true; V2 v = e->ev(nullptr); bool a = v.a & 1;
    if (v.b & 1) return op == T::EqEq || op == T::NotEq;   // x와 z는 ==, !=일 때만 참이다
    return op == T::EqEq || op == T::CaseEq ? a == val : op == T::NotEq || op == T::CaseNe ? a != val : op == T::Tilde ? !a : a; }
};
struct TChk;
struct Item1 { struct TStream* s; u64 t0, seq, delta; Value v; bool ev; };   // 도착을 기다리는 값. ev: 사건으로 셀지
struct TStream : Waiter {   // 단자 하나의 값 흐름. dly만큼 늦춘 값으로 체크를 돌리고 지연 신호를 만든다
  Symbol* y = nullptr; u32 leaf = 0, w = 1; i64 lsb = 0; string name; Ex* e = nullptr; Dep dep; u64 dly = 0; Value raw, cur; Symbol* out = nullptr; Loc ol; bool vec = false, moved = false; u32 waiting = 0;   // waiting: 아직 도착하지 않은 값의 수
  vector<std::pair<TChk*, u8>> now, late;   // 원래 값으로 보는 체크와 늦춘 값으로 보는 체크. u8: 1 기준, 2 데이터
  Value read() const { if (w <= 64) { V2 v = e->ev(nullptr); return Value::mkInt(w, v.a, v.b); } u64* d = WTMP(w); e->evw(nullptr, d); return Value::mkWide(w, d); }
  void fire() override; void init(); void arrive(Value&& v, u64 t0, u64 seq, bool ev); void send(Value&& v, bool ev);
};
enum class TK : u8 { Setup, Hold, SetupHold, Recovery, Removal, RecRem, Width, Period, Skew, TimeSkew, FullSkew, NoChange };
struct Spec { const char* name; TK k; u8 lo, hi; };   // 인수 개수
const Spec SPECS[] = {{"$setup", TK::Setup, 3, 4}, {"$hold", TK::Hold, 3, 4}, {"$setuphold", TK::SetupHold, 4, 9}, {"$recovery", TK::Recovery, 3, 4}, {"$removal", TK::Removal, 3, 4}, {"$recrem", TK::RecRem, 4, 9},
  {"$width", TK::Width, 2, 4}, {"$period", TK::Period, 2, 3}, {"$skew", TK::Skew, 3, 4}, {"$timeskew", TK::TimeSkew, 3, 6}, {"$fullskew", TK::FullSkew, 4, 7}, {"$nochange", TK::NoChange, 4, 5}};
struct TChk {
  TK k; Scope* sc; SrcLoc loc; const char* name; TStream *ref = nullptr, *data = nullptr; u32 m[2] = {M_ANY, M_ANY}; TCond c[2];
  // 두 신호 체크의 위반 구간은 -s < (데이터 시각 - 기준 시각) < h. 나머지는 s가 첫째 한계, h가 둘째 한계다
  i64 s = 0, h = 0; Ex *stampE = nullptr, *checkE = nullptr, *nr = nullptr; Lx* nl = nullptr;
  i64 rs = 0, rh = 0; string key[2], stampK, checkK; int line = 0;   // rs, rh: 적힌 한계(solve가 음수를 0으로 바꾸기 전). key: SDF의 COND와 비교할 글. line: 한계를 마지막으로 바꾼 SDF 줄
  struct Ev { u64 t = 0, seq = 0; bool have = false; } last[2]; u64 vr = ~0ull, vd = ~0ull, vt = ~0ull;   // v*: 마지막으로 보고한 위반
  bool byEvent = false, remain = false, queued = false; u8 fl = 0, act = 0; u64 t0 = 0; i64 wb = 0, pa = 0, pe = 0; bool closed = false; std::deque<u64> hist;   // skew와 nochange의 상태. wb: 지금 구간의 시작, (pa, pe): 지난 구간
  struct Defer : Runnable { TChk* c; void run() override { c->eval(); } } df; struct Timer : Runnable { TChk* c; void run() override { c->defer(); } } tm;
  bool pair() const { return k == TK::SetupHold || k == TK::RecRem; }
  bool off() const { return (!s && !h) || ((s < 0 || h < 0) && s + h <= 1); }   // 위반이 날 수 있는 시각이 없다
  double units(double t) const { return t * std::pow(10.0, sim.prec - sc->unitExp); }
  void defer() { if (!queued) { queued = true; sim.react.push({&df, 0, false}); } }
  void recv(u8 roles, V2 o, V2 n, u64 t, u64 seq); void eval(); void violate(const string& what, const string& detail);
  void rearm() { if (!act || byEvent || (k != TK::TimeSkew && k != TK::FullSkew)) return; u64 l = (u64)(k == TK::FullSkew && act == 2 ? h : s), e = sim.now - t0; sim.later(&tm, e < l ? l - e : 0); }   // 재는 중에 한계가 바뀌면 타이머를 다시 건다
};
struct Group { vector<TStream*> st; vector<TChk*> chk; struct Copy { Signal* s; u32 leaf; i64 lsb; u32 w; TStream* src; }; vector<Copy> copy; };   // 모듈 인스턴스 하나
std::unordered_map<Scope*, Group> groups; vector<Scope*> order; u64 seqNo = 0;

// ---------------------------------------------------------------- 값의 도착
struct Batch : Runnable {   // 같은 시각에 도착하는 값들. 원래 다른 delta에 바뀐 값은 다른 delta에 전달해 클록과 데이터의 앞뒤를 지킨다
  vector<Item1> q; size_t i = 0;
  void run() override;
};
std::map<u64, Batch*> batches; vector<Batch*> batchPool;   // batches: 도착할 시각별. 도는 중인 것도 끝날 때까지 남아 있다
Batch* batchAt(u64 t) { Batch*& b = batches[t]; if (!b) { if (batchPool.empty()) b = new Batch; else { b = batchPool.back(); batchPool.pop_back(); } sim.later(b, t - sim.now); } return b; }
void Batch::run() {   // retime이 값을 모두 옮겨 비어 있을 수도 있다
  if (i < q.size()) {
    u64 t = q[i].t0, d = q[i].delta; while (i < q.size() && q[i].t0 == t && q[i].delta == d) { Item1 x = std::move(q[i++]); x.s->waiting--; x.s->arrive(std::move(x.v), x.t0, x.seq, x.ev); }
    if (i < q.size()) { sim.nbaFns.push_back([this] { run(); }); return; } }
  batches.erase(sim.now); q.clear(); i = 0; batchPool.push_back(this);
}
void TStream::send(Value&& v, bool ev) {   // 지연이 0이어도 먼저 보낸 값이 남아 있으면 그 뒤에 넣는다
  u64 sq = ++seqNo; if (!dly && !waiting) { arrive(std::move(v), sim.now, sq, ev); return; } if (sim.now + dly < sim.now) return;
  waiting++; batchAt(sim.now + dly)->q.push_back({this, sim.now, sq, sim.deltas, std::move(v), ev});
}
void retime() {   // 지연이 바뀐(moved) 단자로 가던 값을 새 도착 시각으로 옮긴다. 이미 지난 시각이면 지금 도착한다
  vector<Item1> v; for (auto& [t, b] : batches) { auto m = std::stable_partition(b->q.begin() + (i64)b->i, b->q.end(), [](const Item1& x) { return !x.s->moved; }); std::move(m, b->q.end(), std::back_inserter(v)); b->q.erase(m, b->q.end()); }
  std::set<Batch*> to; for (Item1& x : v) { u64 t = x.t0 + x.s->dly; if (t < x.t0) { x.s->waiting--; continue; } Batch* b = batchAt(std::max(t, sim.now)); b->q.push_back(std::move(x)); to.insert(b); }
  for (Batch* b : to) std::stable_sort(b->q.begin() + (i64)b->i, b->q.end(), [](const Item1& x, const Item1& y) { return x.seq < y.seq; });
}
void TStream::arrive(Value&& v, u64 t, u64 seq, bool ev) {
  if (wv::same(v.words(), cur.words(), w)) return; V2 o = cur.v2(), n = v.v2(); cur = std::move(v); if (out) storeInt(ol, cur.words(), w); if (ev) for (size_t i = 0; i < late.size(); i++) late[i].first->recv(late[i].second, o, n, t, seq);
}
void TStream::fire() {
  if (!sim.started) return; Value v = read(); if (wv::same(v.words(), raw.words(), w)) return; V2 o = raw.v2(), n = v.v2(); raw = v; for (size_t i = 0; i < now.size(); i++) now[i].first->recv(now[i].second, o, n, sim.now, seqNo); send(std::move(v), true);
}
void TStream::init() { Value v = read(); if (wv::same(v.words(), raw.words(), w)) return; raw = v; send(std::move(v), false); }   // 시뮬레이션이 시작하기 전의 값은 사건이 아니다

// ---------------------------------------------------------------- 판정
void TChk::violate(const string& what, const string& detail) {
  outStr(1, "Timing violation: " + what + strf(" at %g (module units), ", units((double)sim.now)) + detail + ", " + locStr(loc) + ", scope=" + hierName(sc) + "\n");
  if (!nl) return; V2 v = nr->ev(nullptr); if ((v.b & 1) && !(v.a & 1)) return; Loc l; nl->loc(nullptr, l); storeV2(l, {(v.a & 1) && !(v.b & 1) ? 0ull : 1ull, 0}, 1);   // 표 31-13: 0과 1은 뒤집고, x는 0이나 1로, z는 그대로 둔다
}
void TChk::recv(u8 roles, V2 o, V2 n, u64 t, u64 seq) {
  auto lim = [&](double iv, double l) { return strf("interval=%g limit=%g", units(iv), units(l)); };
  switch (k) {
    case TK::Width: {   // 시작 에지와 그 반대 에지 사이가 threshold < 폭 < limit이면 위반(31.4.4)
      bool open = hit(m[0], o, n), close = hit(m[1], o, n); if ((!open && !close) || !c[0].ok()) return; u64 a = last[0].t; bool had = last[0].have; if (open) last[0] = {t, seq, true};
      if (close && had && (i64)(t - a) > h && (i64)(t - a) < s) violate(name, strf("width=%g limit=%g threshold=%g", units((double)(t - a)), units((double)s), units((double)h))); return; }
    case TK::Period: { if (!hit(m[0], o, n) || !c[0].ok()) return; u64 a = last[0].t; bool had = last[0].have; last[0] = {t, seq, true}; if (had && (i64)(t - a) < s) violate(name, strf("period=%g limit=%g", units((double)(t - a)), units((double)s))); return; }
    case TK::Skew: case TK::TimeSkew: case TK::FullSkew: case TK::NoChange:   // 같은 시각의 사건을 모아 끝에 판정한다. 1 기준, 2 데이터, 4와 8은 조건이 거짓인 것, 16은 기준의 뒤 에지
      for (int r = 0; r < 2; r++) if (roles >> r & 1 && hit(m[r], o, n)) fl |= (u8)((c[r].ok() ? 1 : 4) << r); if (k == TK::NoChange && roles & 1 && hit(opposite(m[0]), o, n)) fl |= 16; if (fl) defer(); return;
    default: break; }
  bool re = roles & 1 && hit(m[0], o, n) && c[0].ok(), de = roles & 2 && hit(m[1], o, n) && c[1].ok(); if (!re && !de) return;
  auto on = [](Ex* e) { if (!e) return true; V2 v = e->ev(nullptr); return (v.a & 1) && !(v.b & 1); }; bool stamp = on(stampE), chk = on(checkE); Ev e{t, seq, true}; if (stamp) { if (re) last[0] = e; if (de) last[1] = e; } if (!chk) return;
  // 도착한 순서대로 짝을 짓고 원래 시각으로 계산한다. 같은 시각이면 양쪽 한계가 다 있거나, hold만 있고 데이터가 나중일 때 위반이다
  auto bad = [&](const Ev& r, const Ev& d) { if (!r.have || !d.have) return false; i64 x = (i64)(d.t - r.t); return x ? -s < x && x < h : h > 0 && (s > 0 || (!s && d.seq >= r.seq)); };
  bool a = re && bad(e, last[1]), b = de && bad(last[0], e); if (!a && !b) return; const Ev &r = a ? e : last[0], &d = a ? last[1] : e; i64 x = (i64)(d.t - r.t);
  if ((ref->vec || data->vec) && vr == r.t && vd == d.t && vt == sim.now) return; vr = r.t; vd = d.t; vt = sim.now;   // 벡터는 여러 비트가 바뀌어도 한 번의 전이다(31.8)
  bool su = x < 0 || (!x && a); string nm = name; if (k == TK::SetupHold) nm += su ? " setup" : " hold"; if (k == TK::RecRem) nm += su ? " removal" : " recovery"; violate(nm, lim((double)std::llabs(x), (double)(su ? s : h)));
}
void TChk::eval() {   // 한 시각의 사건을 모두 본 뒤. 같은 시각의 기준과 데이터는 skew 위반이 아니다(31.4)
  queued = false; u64 now = sim.now; bool r = fl & 1, d = fl & 2, rf = fl & 4, dfl = fl & 8, tr = fl & 16; fl = 0; u64 iv = now - t0; auto late = [&](i64 l) { return iv > (u64)l; };
  auto say = [&](i64 l) { violate(name, strf("interval=%g limit=%g", units((double)iv), units((double)l))); }; auto arm = [&](u8 side, i64 l) { act = side; t0 = now; if (!byEvent && l) sim.later(&tm, (u64)l); };
  auto expire = [&](i64 l) { if (!byEvent && act && now - t0 >= (u64)l) { const char* q = act == 2 ? "reference" : "data"; act = 0; violate(name, strf("no %s event within limit=%g", q, units((double)l))); } };
  switch (k) {
    case TK::Skew: if (d && !r && act && late(s)) say(s); if (r) { act = 1; t0 = now; } break;
    case TK::TimeSkew:   // 타이머 방식은 한계가 지나면 바로 보고하고 쉰다. 사건 방식은 데이터가 와야 보고한다(31.4.2)
      if (d && !r && act) { if (late(s)) { say(s); if (!remain) act = 0; } else if (!byEvent) act = 0; }
      if (rf && !remain) act = 0; if (r) { if (d && !byEvent) act = 0; else arm(1, s); } expire(s); break;
    case TK::FullSkew: {   // act: 1 기준이 먼저, 2 데이터가 먼저(31.4.3)
      if (r && d) act = 0; else if (r || d) { u8 me = r ? 1 : 2; i64 l = me == 1 ? h : s; if (act && act != me && !late(l)) act = 0; else { if (act && act != me) say(l); arm(me, me == 1 ? s : h); } }
      if (((rf && act == 1) || (dfl && act == 2)) && !remain && t0 != now) act = 0; if (act) expire(act == 1 ? s : h); break; }
    case TK::NoChange: {   // (앞 에지 - s, 뒤 에지 + h) 안의 데이터 사건. h가 음수면 뒤 에지가 와야 알 수 있다(31.4.6)
      if (d) hist.push_back(now); if (tr && act) { act = 0; closed = true; pa = wb; pe = (i64)now + h; }
      vector<u64> bad; auto scan = [&](auto in) { for (auto i = hist.begin(); i != hist.end();) if (in((i64)*i)) { bad.push_back(*i); i = hist.erase(i); } else ++i; }; if (closed) scan([&](i64 p) { return p > pa && p < pe; });
      if (r) { act = 1; wb = (i64)now - s; } if (act && h >= 0) scan([&](i64 p) { return p > wb; }); while (!hist.empty() && (i64)hist.front() <= (act ? wb : (i64)now - s)) hist.pop_front();
      for (u64 p : bad) violate(name, strf("data event at %g", units((double)p))); break; }
    default: break; }
}

// ---------------------------------------------------------------- 지연 정하기(31.9)
using Report = std::function<void(TChk*, const string&, bool ours)>;   // ours: 적힌 한계가 아니라 이 모듈의 체크들이 서로 맞지 않아서 바꾼 것
void solve(Group& g, const Report& warn) {   // 두 한계 체크마다 r >= d + 1 - s, d >= r + 1 - h가 되는 가장 작은 지연을 찾는다. 한계가 0이면 1을 더하지 않는다
  for (TChk* c : g.chk) if (c->pair()) {
    c->s = c->rs; c->h = c->rh; if (c->s >= 0 && c->h >= 0) continue;
    if (c->s + c->h <= 0) { warn(c, "the sum of the limits must be positive; the negative limit is changed to 0", false); c->s = std::max<i64>(c->s, 0); c->h = std::max<i64>(c->h, 0); }
    else if (c->s + c->h == 1) warn(c, "the window contains no simulation tick, so it can never report a violation", false); }
  for (;;) {
    for (auto* s : g.st) s->dly = 0; bool ch = true;
    for (size_t n = 0; ch && n <= g.st.size() + 1; n++) { ch = false; auto up = [&](TStream* t, i64 v) { if (v > (i64)t->dly) { t->dly = (u64)v; ch = true; } }; for (TChk* c : g.chk) if (c->pair() && !c->off()) { up(c->ref, (i64)c->data->dly + (c->s ? 1 - c->s : 0)); up(c->data, (i64)c->ref->dly + (c->h ? 1 - c->h : 0)); } }
    if (!ch) return; TChk* w = nullptr; bool hs = false; i64 best = 0;   // 풀리지 않으면 절댓값이 가장 작은 음수 한계를 0으로 바꾼다
    for (TChk* c : g.chk) if (c->pair() && !c->off()) for (int k = 0; k < 2; k++) { i64 v = k ? c->h : c->s; if (v < 0 && (!w || v > best)) { w = c; hs = k; best = v; } }
    if (!w) return; warn(w, strf("the negative limits of this module's timing checks cannot all be met by delaying signals; the %s limit is changed to 0", w->k == TK::SetupHold ? hs ? "hold" : "setup" : hs ? "recovery" : "removal"), true); (hs ? w->h : w->s) = 0; }
}

// ---------------------------------------------------------------- SDF의 한계(32장)
struct SdfMap { const char* kw; TK k; char f[2]; };   // SDF 항목의 두 값이 들어갈 한계. 0이면 그 값을 쓰지 않는다
const SdfMap SDFMAP[] = {{"SETUP", TK::Setup, {'s', 0}}, {"SETUP", TK::SetupHold, {'s', 0}}, {"HOLD", TK::Hold, {'h', 0}}, {"HOLD", TK::SetupHold, {'h', 0}}, {"SETUPHOLD", TK::Setup, {'s', 0}}, {"SETUPHOLD", TK::Hold, {0, 'h'}}, {"SETUPHOLD", TK::SetupHold, {'s', 'h'}},
  {"RECOVERY", TK::Recovery, {'h', 0}}, {"RECOVERY", TK::RecRem, {'h', 0}}, {"REMOVAL", TK::Removal, {'s', 0}}, {"REMOVAL", TK::RecRem, {'s', 0}}, {"RECREM", TK::Recovery, {'h', 0}}, {"RECREM", TK::Removal, {0, 's'}}, {"RECREM", TK::RecRem, {'h', 's'}},
  {"WIDTH", TK::Width, {'s', 0}}, {"PERIOD", TK::Period, {'s', 0}}, {"SKEW", TK::Skew, {'s', 0}}, {"TIMESKEW", TK::TimeSkew, {'s', 0}}, {"FULLSKEW", TK::FullSkew, {'s', 'h'}}, {"BIDIRECTSKEW", TK::FullSkew, {'s', 'h'}}, {"NOCHANGE", TK::NoChange, {'s', 'h'}}};
bool fits(const TChk* c, int r, const SdfEv& e) {   // 조건, 에지, 비트를 적지 않은 SDF 사건은 모두와 맞고, 적었으면 같아야 한다
  const TStream* t = r ? c->data : c->ref; if (!t || t->y->sc != c->sc || *t->y->name != e.name || (e.edge && e.edge != c->m[r]) || (!e.cond.empty() && e.cond != c->key[r])) return false; if (!e.sel) return true;
  const Type* y = t->y->ty; return t->w == 1 && y->k == Type::PArray && (i64)y->w == std::llabs(y->l - y->r) + 1 && e.idx == (y->l > y->r ? y->r + t->lsb : y->r - t->lsb); }
std::set<Scope*> sdfDirty;   // 지연을 다시 정해야 하는 인스턴스
struct Bind {   // 체크 하나를 만드는 동안의 도우미
  Elab& E; Scope* s; Item* it; const char* name;
  [[noreturn]] void bad(SrcLoc l, const string& m) { E.err(l, "%s: %s", name, m.c_str()); throw CompileError{}; }
  static const Expr* base(const Expr* e) { while (e->k == EK::Index || e->k == EK::PartSel || e->k == EK::PlusSel || e->k == EK::MinusSel) e = e->a[0]; return e; }
  BX* local(Expr* e, const char* role) {   // 이 모듈의 신호나 그 상수 선택
    const Expr* b = base(e); if (b->k == EK::Member && b->a[0]->k == EK::Ident) { for (auto& p : s->ports) if (p.isIf && p.name == b->a[0]->name) return E.bind(e, s); }
    if (b->k == EK::Member) bad(e->loc, string("the ") + role + " must be a signal of this module, not a hierarchical name"); Symbol* y = b->k == EK::Ident ? E.findIn(s, b->name) : nullptr;
    if (!y || (y->k != Symbol::Var && y->k != Symbol::Net)) bad(e->loc, string("the ") + role + " must be a signal declared in this module"); return E.bind(e, s); }
  TStream* stream(Expr* e, const char* role) {
    BX* b = local(e, role); Signal* g; u32 lf, w; i64 ls; bool p; if (!b->ty->bits()) bad(e->loc, string("the ") + role + " must be a scalar or a packed vector"); if (!E.sigRef(b, g, lf, ls, w, p)) bad(e->loc, string("the ") + role + " must use constant selects that are in range");
    BX* q = b; while (!q->k.empty()) q = q->k[0]; Group& G = groups[s]; for (auto* t : G.st) if (t->y == q->sym && t->leaf == lf && t->lsb == (p ? ls : 0) && t->w == b->ty->w) return t;
    auto* t = new TStream; t->y = q->sym; t->leaf = lf; t->lsb = p ? ls : 0; t->w = b->ty->w; t->vec = t->w > 1; t->name = *q->sym->name; t->e = E.lower(b); t->raw = t->cur = Value::mkX(t->w); vector<Dep> d; E.deps(b, d); if (d.size() == 1) t->dep = d[0]; if (G.st.empty() && G.chk.empty()) order.push_back(s); G.st.push_back(t); return t; }
  void event(TChk* c, int r, Expr* e, bool needEdge) {   // 기준(r=0)이나 데이터(r=1) 사건
    const char* role = r ? "data event" : "reference event"; if (!e) bad(it->loc, string("the ") + role + " is missing"); Expr* x = e->k == EK::EdgeE ? e->a[0] : e; T op = e->k == EK::EdgeE ? e->op : T::Eof; u32 m = op == T::kw_posedge ? M_POS : op == T::kw_negedge ? M_NEG : op == T::kw_edge ? M_POS | M_NEG : M_ANY;
    if (e->k == EK::EdgeE && e->name) { m = 0; string t = *e->name + ","; size_t i = 0; for (size_t j; (j = t.find(',', i)) != string::npos; i = j + 1) { string d = t.substr(i, j - i); int q[2] = {-1, -1}; if (d.size() == 2) for (int z = 0; z < 2; z++) { char ch = (char)tolower(d[z]); q[z] = ch == '0' ? 0 : ch == '1' ? 1 : ch == 'x' || ch == 'z' ? 2 : -1; } if (q[0] < 0 || q[1] < 0 || q[0] == q[1]) bad(e->loc, "'" + d + "' is not an edge descriptor"); m |= 1u << (q[0] * 3 + q[1]); } }
    if (needEdge && m == M_ANY) bad(e->loc, string("the ") + role + " needs an edge"); if (c->k == TK::NoChange && !r && m != M_POS && m != M_NEG) bad(e->loc, "the reference event must use posedge or negedge"); if (c->k == TK::NoChange && !r && e->name) bad(e->loc, "the reference event cannot use an edge list");
    c->m[r] = m; (r ? c->data : c->ref) = stream(x, role); if (e->k == EK::EdgeE && e->a.size() > 1) { c->c[r] = cond(e->a[1]); c->key[r] = condKey(e->a[1]); } }
  TCond cond(Expr* e) {   // 신호, ~신호, 신호와 0이나 1의 비교. 여러 신호는 specify 밖에서 합쳐야 한다(31.7)
    static const char* M = "a condition must be a signal, ~signal, or a comparison (===, !==, ==, !=) of a signal with 1'b0 or 1'b1; combine several signals outside the specify block"; TCond c; Expr* x = e;
    if (e->k == EK::Unary && e->op == T::Tilde) { c.op = T::Tilde; x = e->a[0]; } else if (e->k == EK::Binary && (e->op == T::EqEq || e->op == T::NotEq || e->op == T::CaseEq || e->op == T::CaseNe)) { BX* v = e->a[1]->k == EK::Number ? E.bind(e->a[1], s) : nullptr; if (!v || !v->isConst || !v->ty->bits() || (v->ty->w != 1 && !v->unsized) || v->cv.hasX() || v->cv.toI64(false) < 0 || v->cv.toI64(false) > 1) bad(e->loc, M); c.op = e->op; c.val = v->cv.toI64(false); x = e->a[0]; }
    const Expr* b = base(x); if (b->k != EK::Ident && b->k != EK::Member) bad(e->loc, M); BX* v = E.bind(x, s); const BX* q = v; while (!q->k.empty()) q = q->k[0]; if (!v->ty->bits() || q->op != BO::Sig) bad(e->loc, M); if (v->ty->w > 1) v = E.partSel(v, 0, 1, e->loc); c.e = E.lower(v); return c; }
  i64 limit(Expr* e, const char* what, bool neg) {
    if (!e) bad(it->loc, string("the ") + what + " is missing"); BX* b = E.bind(e, s); if (!b->isConst || !(b->ty->bits() || b->ty->isReal()) || (b->ty->bits() && b->cv.hasX())) bad(e->loc, string("the ") + what + " must be a constant without x or z"); bool re = b->ty->isReal(); double d = re ? b->cv.r : wv::toReal(b->cv.words(), b->ty->w, b->ty->sg);
    double t = std::fabs(d) * std::pow(10.0, s->unitExp - sim.prec); if (d < 0 && !neg) bad(e->loc, string("the ") + what + " cannot be negative"); if (d < 0 && t >= 4e18) return -(i64)4e18; if (!(t < 4e18)) bad(e->loc, string("the ") + what + " is too large"); i64 v = (i64)(d < 0 && !re ? (u64)0 - scaleDelay(b->cv, true, s) : scaleDelay(re ? Value::mkReal(std::fabs(d)) : b->cv, b->ty->sg, s)); return d < 0 ? -v : v; }
  bool flag(Expr* e, const char* what) { if (!e) return false; BX* b = E.bind(e, s); if (!b->isConst || !b->ty->bits()) bad(e->loc, string("the ") + what + " must be a constant"); return b->cv.isTrue(); }
  Ex* gate(Expr* e) { if (!e) return nullptr; BX* b = E.bind(e, s); if (!b->ty->bits() && !b->ty->isReal()) bad(e->loc, "the timestamp and timecheck conditions must be numbers"); return E.lowerBool(b); }
  void notifier(TChk* c, Expr* e) {
    if (!e) return; Symbol* y = e->k == EK::Ident ? E.findIn(s, e->name) : nullptr; if (y) E.resolve(y); if (!y || y->k != Symbol::Var || !y->ty->bits() || y->ty->w != 1 || y->isConst) bad(e->loc, "the notifier must be a 1-bit variable declared in this module"); BX* b = E.bind(e, s); c->nr = E.lower(b); c->nl = E.lowerL(b); }
  void copy(Expr* dst, Expr* src, const char* role) {   // 지연 신호. -gspecify가 없으면 원래 신호를 그대로 잇는다
    if (!dst) return; if (!src) bad(it->loc, "the event of a delayed signal is missing"); if (src->k == EK::EdgeE) src = src->a[0]; string what = string("delayed ") + role; const Expr* n = base(dst); Symbol* y = n->k == EK::Ident ? E.findIn(s, n->name) : nullptr; if (!y || y->k != Symbol::Net) bad(dst->loc, "the " + what + " must be a net declared in this module");
    BX *d = E.bind(dst, s), *b = local(src, role); Signal* g; u32 lf, w; i64 ls; bool p; if (!d->ty->bits() || !E.sigRef(d, g, lf, ls, w, p)) bad(dst->loc, "the " + what + " must use constant selects that are in range"); TStream* t = stream(src, role); if (d->ty->w != t->w) bad(dst->loc, "the " + what + strf(" is %u bits wide but its source is %u bits", d->ty->w, t->w));
    if (!p) ls = 0; if (y == t->y) bad(dst->loc, "the " + what + " must differ from its source"); auto& V = groups[s].copy; for (auto& c : V) if (c.s == g && c.leaf == lf && c.lsb < ls + (i64)d->ty->w && ls < c.lsb + (i64)c.w) { if (c.src == t && c.lsb == ls && c.w == d->ty->w) return; bad(dst->loc, "the " + what + " '" + *y->name + "' is already used for a different source"); } V.push_back({g, lf, ls, d->ty->w, t});
    if (!opt.specify) { E.contAssign(s, d, b, nullptr, T::Eof, T::Eof, dst->loc); E.cas.back()->imm = true; return; }
    if (!t->out) { Symbol* o = t->out = new Symbol; o->k = Symbol::Var; o->name = intern(t->name + "$delayed"); o->loc = dst->loc; o->sc = s; o->ty = tyBits(t->w, false, true); o->state = 2; Signal* q = new Signal; q->ty = o->ty; q->sym = o; q->v = Value::mkX(t->w); o->sig = q; E.lowerL(E.symRef(o, dst->loc, s))->loc(nullptr, t->ol); }
    E.contAssign(s, d, E.symRef(t->out, dst->loc, s), nullptr, T::Eof, T::Eof, dst->loc); E.cas.back()->imm = true; }
};
}  // namespace

void Elab::noteDelayed(Scope* s, Item* sp) {   // 지연 신호는 드라이버가 하나 더 있는 net이다. 포트를 잇기 전에 알려 준다
  std::set<std::pair<Atom, i64>> seen; for (Item* it : sp->items) if (it->k == IK::TimingCheck && (*it->name == "$setuphold" || *it->name == "$recrem")) for (size_t i = 7; i < it->list.size() && i < 9; i++) if (Expr* e = it->list[i]) {
    const Expr* b = Bind::base(e); if (b->k != EK::Ident || !findIn(s, b->name)) continue; i64 ix = -1; if (b != e) { struct K { bool &r, o; ~K() { r = o; } } keep{quietBind, quietBind}; quietBind = true; try { BX* x = bind(e, s); Signal* g; u32 lf, w; i64 ls; bool p; if (!sigRef(x, g, lf, ls, w, p)) continue; ix = ls; } catch (CompileError&) { continue; } } if (seen.insert({b->name, ix}).second) noteDrive(s, e); }
}
void Elab::bindTiming(Scope* s, Item* it) {
  const Spec* sp = nullptr; for (auto& x : SPECS) if (*it->name == x.name) sp = &x; if (!sp) { err(it->loc, "'%s' is not a timing check", it->name->c_str()); return; } auto a = it->list; if (a.size() == 1 && !a[0]) a.clear();
  if (a.size() < sp->lo || a.size() > sp->hi) { err(it->loc, "%s takes %d to %d arguments (%zu given)", sp->name, sp->lo, sp->hi, a.size()); return; } a.resize(9, nullptr); Bind B{*this, s, it, sp->name}; bool pr = sp->k == TK::SetupHold || sp->k == TK::RecRem;
  if (!opt.specify) { if (pr) { B.copy(a[7], a[0], "reference"); B.copy(a[8], a[1], "data"); } return; }
  auto* c = new TChk; c->k = sp->k; c->sc = s; c->loc = it->loc; c->name = sp->name; c->df.c = c->tm.c = c; bool one = c->k == TK::Width || c->k == TK::Period; int rf = c->k == TK::Setup ? 1 : 0;   // $setup만 데이터가 먼저 온다
  B.event(c, 0, a[rf], one); if (!one) B.event(c, 1, a[1 - rf], false);
  switch (c->k) {
    case TK::Setup: case TK::Removal: c->s = B.limit(a[2], "limit", false); B.notifier(c, a[3]); break;
    case TK::Hold: case TK::Recovery: c->h = B.limit(a[2], "limit", false); B.notifier(c, a[3]); break;
    case TK::SetupHold: c->s = B.limit(a[2], "setup limit", true); c->h = B.limit(a[3], "hold limit", true); break;
    case TK::RecRem: c->h = B.limit(a[2], "recovery limit", true); c->s = B.limit(a[3], "removal limit", true); break;
    case TK::Width: c->m[1] = opposite(c->m[0]); c->s = B.limit(a[1], "limit", false); if (a[2]) c->h = B.limit(a[2], "threshold", false); else if (a[3]) B.bad(it->loc, "a notifier needs a threshold before it"); B.notifier(c, a[3]); break;
    case TK::Period: c->s = B.limit(a[1], "limit", false); B.notifier(c, a[2]); break;
    case TK::Skew: c->s = B.limit(a[2], "limit", false); B.notifier(c, a[3]); break;
    case TK::TimeSkew: c->s = B.limit(a[2], "limit", false); B.notifier(c, a[3]); c->byEvent = B.flag(a[4], "event_based_flag"); c->remain = B.flag(a[5], "remain_active_flag"); break;
    case TK::FullSkew: c->s = B.limit(a[2], "first limit", false); c->h = B.limit(a[3], "second limit", false); B.notifier(c, a[4]); c->byEvent = B.flag(a[5], "event_based_flag"); c->remain = B.flag(a[6], "remain_active_flag"); break;
    case TK::NoChange: c->s = B.limit(a[2], "start edge offset", true); c->h = B.limit(a[3], "end edge offset", true); B.notifier(c, a[4]); break; }
  if (pr) {
    B.notifier(c, a[4]); c->stampE = B.gate(a[5]); c->checkE = B.gate(a[6]); c->stampK = condKey(a[5]); c->checkK = condKey(a[6]); c->rs = c->s; c->rh = c->h;
    B.copy(a[7], a[0], "reference"); B.copy(a[8], a[1], "data"); }
  bool raw = c->k == TK::Skew || c->k == TK::TimeSkew || c->k == TK::FullSkew; auto add = [&](TStream* t, u8 r) { auto& v = raw ? t->now : t->late; if (!v.empty() && v.back().first == c) v.back().second |= r; else v.push_back({c, r}); }; add(c->ref, 1); if (c->data) add(c->data, 2); groups[s].chk.push_back(c);
}
void Elab::finishTiming() { if (opt.specify) for (Scope* s : order) { Group& g = groups[s]; solve(g, [](TChk* c, const string& m, bool) { warnAt(c->loc, "%s: %s", c->name, m.c_str()); }); for (auto* t : g.st) if (t->dep.sig) addDep(t->dep, t); } }
u32 sdfEdge(const string& n) {   // SDF의 에지 이름. 모르면 0
  static const std::map<string, u32> E = {{"POSEDGE", M_POS}, {"NEGEDGE", M_NEG}, {"01", 1u << 1}, {"0Z", 1u << 2}, {"10", 1u << 3}, {"1Z", 1u << 5}, {"Z0", 1u << 6}, {"Z1", 1u << 7}}; auto i = E.find(n); return i == E.end() ? 0 : i->second; }
bool sdfTiming(Scope* c, const SdfTchk& k, const SdfSay& say, bool info) {   // 인스턴스 하나에서 맞는 체크의 한계를 바꾼다. 맞는 것이 없으면 false
  auto g = groups.find(c); if (g == groups.end()) return false; bool any = false; string in = hierName(c); const char* kw = k.kw.c_str();
  auto shown = [](const SdfEv& e) { return e.name + (e.sel ? "[" + std::to_string(e.idx) + "]" : ""); }; bool dfirst = k.kw == "SETUP" || k.kw == "HOLD" || k.kw == "SETUPHOLD", one = k.kw == "WIDTH" || k.kw == "PERIOD";
  for (TChk* t : g->second.chk) for (const SdfMap& m : SDFMAP) if (t->k == m.k && k.kw == m.kw) {
    if (!(m.f[0] && k.has[0]) && !(m.f[1] && k.has[1])) continue; if (!fits(t, 0, k.ref) || (!one && !fits(t, 1, k.data)) || (!k.stamp.empty() && k.stamp != t->stampK) || (!k.check.empty() && k.check != t->checkK)) continue; any = true;
    i64 v[2] = {0, 0}; bool ok = true, zero = false; double x = 0; bool lone = t->k == TK::Setup || t->k == TK::Hold || t->k == TK::Recovery || t->k == TK::Removal;
    for (int i = 0; i < 2 && ok; i++) if (m.f[i] && k.has[i]) {
      x = sdfScale(k.v[i], k.exp, c); if (!(std::fabs(x) * std::pow(10.0, c->unitExp - sim.prec) < 4e18)) { say(k.line, "ERROR", strf("unrepresentable %s limit for %s in %s; limits unchanged", kw, t->name, in.c_str())); ok = false; break; }
      if (x < 0 && lone) { string n = t->name + 1; for (char& q : n) q = (char)toupper(q); say(k.line, "ERROR", strf("negative %s limit on standalone %s in %s; using zero.", n.c_str(), n.c_str(), in.c_str())); zero = true; x = 0; }
      if (x < 0 && !t->pair() && t->k != TK::NoChange) { say(k.line, "ERROR", strf("invalid %s limit", kw)); ok = false; break; }
      v[i] = (i64)scaleDelay(Value::mkReal(std::fabs(x)), true, c); if (x < 0) v[i] = -v[i]; }
    if (!ok) continue; i64 &s = t->pair() ? t->rs : t->s, &h = t->pair() ? t->rh : t->h, os = s, oh = h; for (int i = 0; i < 2; i++) if (m.f[i] && k.has[i]) (m.f[i] == 's' ? s : h) = v[i];
    bool same = t->pair() && s == os && h == oh; t->line = k.line; if (t->pair()) sdfDirty.insert(c); else if (s != os || h != oh) t->rearm(); if (!info) continue;
    if (one) { say(k.line, "INFO", strf("%s %s limit %g", kw, shown(k.ref).c_str(), x)); continue; } string r = shown(dfirst ? k.data : k.ref) + " -> " + shown(dfirst ? k.ref : k.data) + " "; string n = t->name + 1; for (char& q : n) q = (char)toupper(q);
    say(k.line, "INFO", k.kw + " " + r + (zero ? "negative " + n + " set to zero" : same ? "limits unchanged" : m.f[1] || k.kw == "SETUPHOLD" || k.kw == "RECREM" ? string("annotated") : strf("requested limit %g", x)) + " (" + t->name + " in " + in + ")"); }
  return any;
}
void sdfTimingDone(const SdfSay& say) {   // 파일을 다 읽은 뒤 한 번만 지연을 다시 정한다. 앞뒤 항목이 합쳐져야 맞는 한계가 많다
  bool any = false; vector<TStream*> mv; for (Scope* c : order) if (sdfDirty.count(c)) {
    Group& g = groups[c]; vector<u64> old; for (auto* t : g.st) old.push_back(t->dly); int l = 0; for (auto* t : g.chk) l = std::max(l, t->line);
    solve(g, [&](TChk* t, const string& m, bool ours) { if (t->line || ours) say(t->line ? t->line : l, "WARNING", string(t->name) + " in " + hierName(c) + ": " + m); });
    for (size_t i = 0; i < old.size(); i++) if (g.st[i]->dly != old[i]) { any = true; if (g.st[i]->waiting) { g.st[i]->moved = true; mv.push_back(g.st[i]); } } for (auto* t : g.chk) t->line = 0; }
  sdfDirty.clear(); if (any && !mv.empty()) retime(); for (auto* t : mv) t->moved = false;
}
void startTiming() { if (opt.specify) for (Scope* s : order) for (auto* t : groups[s].st) t->init(); }   // 시각 0의 실행을 시작하기 직전
