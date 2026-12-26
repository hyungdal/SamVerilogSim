// 신호 쓰기와 통지, 스레드, 명령 실행, 시각 진행
#include "elab.h"
#include "nodes.h"
#include "net.h"

Sim sim; bool gSoft = false, gNoMake = false; u32 gOob = 0;
void nullDeref(SrcLoc l) { if (gSoft) throw NullSoft{}; fflush(stdout); fprintf(stderr, "%s: null object access\n", locStr(l).c_str()); rtFatal("simulation stopped by a null object access at time %llu", (unsigned long long)sim.now); }

// ---------------------------------------------------------------- 통지
void addSens(Signal* s, const Sens& e) { if (s->holes) for (auto& q : s->sens) if (!q.w) { q = e; s->holes--; return; } s->sens.push_back(e); }
void delSens(Signal* s, Waiter* w) { for (auto& q : s->sens) if (q.w == w) { q.w = nullptr; s->holes++; } }
void addDep(const Dep& d, Waiter* w, u8 edge) { u64 m = ~0ull; if (d.hi >= 0 && d.lo < 64) m = (d.hi >= 63 ? ~0ull : (1ull << (d.hi + 1)) - 1) & ~((1ull << d.lo) - 1); addSens(d.sig, {w, m, d.l0, d.l1, d.lo, d.hi, edge}); }
void wakeAll(WaitList* l) { if (l->w.empty()) return; vector<Waiter*> t = l->w; for (Waiter* w : t) w->fire(); }
void notifyAny(Signal* s, u32 leaf) { for (size_t i = 0, n = s->sens.size(); i < n; i++) { const Sens& e = s->sens[i]; if (e.w && leaf >= e.l0 && leaf <= e.l1 && !e.edge) e.w->fire(); } }
static bool rangeDiff(const u64* x, const u64* y, u32 w, i32 lo, i32 hi) { u32 n = nW(w); for (i32 q = lo / 64; q <= hi / 64 && q < (i32)n; q++) { u64 m = ~0ull; if (q == lo / 64) m &= ~0ull << (lo % 64); if (q == hi / 64) m &= maskW(hi % 64 + 1); if (((x[q] ^ y[q]) | (x[n + q] ^ y[n + q])) & m) return true; } return false; }
static void notifyWide(Signal* s, u32 leaf, const u64* o, const u64* v, u32 w) {
  for (size_t i = 0, n = s->sens.size(); i < n; i++) { const Sens& e = s->sens[i]; if (!e.w || leaf < e.l0 || leaf > e.l1) continue;
    if (e.edge) { if ((u32)e.lo >= w) continue; V2 a = wv::bit(o, w, (u32)e.lo), b = wv::bit(v, w, (u32)e.lo); Sens t = e; t.lo = 0; if (!edgeHit(t, a, b)) continue; } else if (e.hi >= 0 && !rangeDiff(o, v, w, e.lo, e.hi)) continue;
    e.w->fire(); }
}
void sigPre(Signal* s) { if ((s->flags & SF_SAMPLE) && s->preTime != sim.now) { if (!s->pre) s->pre = new Value; *s->pre = s->v; s->preTime = sim.now; } if (s->flags & SF_VCD) vcdMark(s); }
const Value& sampledVal(Signal* s) { return s->preTime == sim.now && s->pre ? *s->pre : s->v; }

// ---------------------------------------------------------------- force / 절차적 연속 대입
struct ForceStmt : Waiter, Runnable {
  Ex* rhs = nullptr; u32 w = 0; bool isInt = true, isForce = true, on = false, queued = false, reg = false; vector<CaTarget> t; vector<Dep> deps;
  void fire() override { if (on && !queued) { queued = true; sim.push(this); } }
  void run() override { queued = false; if (on) apply(false); }
  void apply(bool claim); void drop(bool release);
};
struct ForceInfo { struct L { vector<ForceStmt*> f, a; Value shadow; }; std::map<u32, L> m; };
bool isForced(Signal* s, u32 leaf, u32 bit, V2& under) { if (!s->force) return false; auto it = s->force->m.find(leaf); if (it == s->force->m.end() || bit >= it->second.f.size() || !it->second.f[bit]) return false; if (it->second.shadow.k == VK::Int) under = wv::bit(it->second.shadow.words(), it->second.shadow.w, bit); return true; }
static bool shadowed(Signal* s) { return (s->flags & SF_NET) || s->contDriven; }
// 강제된 비트는 이전 값을 지키도록 새 값을 고친다
static bool forceMerge(Signal* s, u32 leaf, const Value& cur, Value& nv) {
  auto it = s->force->m.find(leaf); if (it == s->force->m.end()) return true; auto& L = it->second; if (shadowed(s)) L.shadow = nv;
  if (cur.k != VK::Int) return !(L.f[0] || L.a[0]); for (u32 i = 0; i < cur.w; i++) if (L.f[i] || L.a[i]) { V2 b = wv::bit(cur.words(), cur.w, i); wv::setBit(nv.words(), cur.w, i, (u32)b.a, (u32)b.b); } return true;
}
static void rawSet(Signal* s, u32 leaf, Value* v, Value&& nv) {   // 값을 바꾸고 알린다
  if (v->k == VK::Int && nv.k == VK::Int) { if (wv::same(v->words(), nv.words(), v->w)) return; if (s->flags & (SF_SAMPLE | SF_VCD)) sigPre(s); Value o = std::move(*v); *v = std::move(nv); if (v->w <= 64) notify(s, leaf, (o.a ^ v->a) | (o.b ^ v->b), {o.a, o.b}, {v->a, v->b}); else notifyWide(s, leaf, o.p, v->p, v->w); return; }
  if (v->k == VK::Real && nv.k == VK::Real && (v->r == nv.r || (std::isnan(v->r) && std::isnan(nv.r)))) { v->r = nv.r; return; }   // 0.0과 -0.0은 같은 값이라 이벤트가 아니다
  if (s->flags & (SF_SAMPLE | SF_VCD)) sigPre(s); *v = std::move(nv); notifyAny(s, leaf);
}
static void slowSet(Signal* s, u32 leaf, Value* v, Value&& nv) { if ((s->flags & SF_FORCE) && !forceMerge(s, leaf, *v, nv)) return; rawSet(s, leaf, v, std::move(nv)); }
void sigSlowSet(Signal* s, V2 nv) { slowSet(s, 0, &s->v, Value::mkInt(s->v.w, nv.a, nv.b)); }
static void forceNet(const vector<CaTarget>& t) { for (auto& x : t) if (Signal* s = x.l.sig; s->net && x.l.leaf < s->net->size()) if (Resolver* r = (*s->net)[x.l.leaf].res; r && !r->trans.empty()) r->update(); }   // force한 값은 tran과 분리된 포트를 지나간다
void ForceStmt::apply(bool claim) {
  Value v; if (isInt) { u64* q = WTMP(w); rhs->evw(nullptr, q); v = Value::mkWide(w, q); } else rhs->evv(nullptr, v);
  for (auto& x : t) { Signal* s = x.l.sig; Value* c = x.l.v; if (!s->force) s->force = new ForceInfo; u32 n = c->k == VK::Int ? c->w : 1; auto& L = s->force->m[x.l.leaf]; if (L.f.empty()) { L.f.resize(n); L.a.resize(n); L.shadow = *c; } s->flags |= SF_FORCE;
    if (c->k != VK::Int) { auto& own = isForce ? L.f[0] : L.a[0]; if (claim) own = this; if (own == this && (isForce || !L.f[0])) rawSet(s, x.l.leaf, c, Value(v)); continue; }
    Value nv = *c; u32 lsb = x.l.part ? (u32)x.l.lsb : 0; for (u32 i = 0; i < x.w; i++) { auto& own = isForce ? L.f[lsb + i] : L.a[lsb + i]; if (claim) own = this; if (own != this || (!isForce && L.f[lsb + i])) continue; V2 b = wv::bit(v.words(), w, x.off + i); wv::setBit(nv.words(), nv.w, lsb + i, (u32)b.a, (u32)b.b); } rawSet(s, x.l.leaf, c, std::move(nv)); }
  if (isForce) forceNet(t);
}
static void releaseTargets(const vector<CaTarget>& t, bool isForce) {
  for (auto& x : t) { Signal* s = x.l.sig; if (!s->force) continue; auto it = s->force->m.find(x.l.leaf); if (it == s->force->m.end()) continue; auto& L = it->second; Value* c = x.l.v; bool sh = shadowed(s); vector<ForceStmt*> again; Value nv = *c;
    u32 lsb = x.l.part ? (u32)x.l.lsb : 0, n = c->k == VK::Int ? x.w : 1; bool any = false; for (u32 i = 0; i < n; i++) { u32 b = lsb + i; if (isForce) { if (!L.f[b]) continue; L.f[b] = nullptr; if (L.a[b]) { again.push_back(L.a[b]); continue; } } else { if (!L.a[b]) continue; L.a[b] = nullptr; if (L.f[b]) continue; } any = true; if (sh) { if (c->k != VK::Int) nv = L.shadow; else { V2 q = wv::bit(L.shadow.words(), L.shadow.w, b); wv::setBit(nv.words(), nv.w, b, (u32)q.a, (u32)q.b); } } }
    bool left = false; for (auto* f : L.f) if (f) left = true; for (auto* f : L.a) if (f) left = true; if (!left) { s->force->m.erase(it); if (s->force->m.empty()) { delete s->force; s->force = nullptr; s->flags &= ~SF_FORCE; } }
    if (any && sh) rawSet(s, x.l.leaf, c, std::move(nv)); std::sort(again.begin(), again.end()); again.erase(std::unique(again.begin(), again.end()), again.end()); for (auto* f : again) f->apply(false); }
  if (isForce) forceNet(t);
}
void Elab::forceStmt(CodeGen& g, ast::Stmt* st) {
  SrcLoc l = st->loc; bool isF = st->k == ast::SK::Force || st->k == ast::SK::Release, on = st->k == ast::SK::Force || st->k == ast::SK::ProcAssign; const char* what = isF ? "force" : "assign"; BX* lv = bind(st->e, g.sc); if (!isLv(lv)) { err(l, "invalid %s target", what); throw CompileError{}; } { BX* q = lv; while (!q->k.empty()) q = q->k[0]; if (on && q->sym && q->sym->isConst && q->sym->k == Symbol::Var) { err(l, "'%s' is a constant and cannot be assigned", q->sym->name->c_str()); throw CompileError{}; } }
  auto* f = new ForceStmt; f->isForce = isF; f->w = lv->ty->w; f->isInt = lv->ty->bits(); vector<BX*> t; lvTargets(lv, t); u32 off = lv->ty->w;
  auto outside = [](BX* b) { for (; !b->k.empty(); b = b->k[0]) { if (b->op == BO::Elem && b->k[0]->ty->k == Type::Fixed && b->k[1]->isConst) { if (b->k[1]->cv.hasX()) return true; i64 i = b->k[0]->ty->pos(b->k[1]->cv.toI64(b->k[1]->ty->sg)); if (i < 0 || i >= (i64)b->k[0]->ty->count()) return true; } else if (b->op == BO::Sel && b->k.size() == 1 && (b->n + b->sw <= 0 || b->n >= (i64)b->k[0]->ty->w)) return true; } return false; };
  std::function<void(BX*, u32)> add = [&](BX* b, u32 o) {
    if (outside(b)) { warnAt(l, "%s target is out of range and is ignored", what); return; }
    if (b->op == BO::Sel && b->k.size() == 1 && b->ty->bits() && (b->n < 0 || b->n + b->sw > (i64)b->k[0]->ty->w)) { i64 lo = std::max<i64>(b->n, 0), hi = std::min<i64>(b->n + b->sw, b->k[0]->ty->w); u32 cut = (u32)(lo - b->n); warnAt(l, "%s target is partly out of range", what); BX* c = partSel(b->k[0], lo, (u32)(hi - lo), l); add(c, o + cut); return; }   // 범위 안의 비트만 적용한다
    if (b->ty->aggr()) { err(l, "%s of an unpacked aggregate is not supported", what); throw CompileError{}; } Signal* s; u32 lf, w; i64 ls; bool p; if (!sigRef(b, s, lf, ls, w, p)) { BX* r = b; while (!r->k.empty() && r->op != BO::Prop) r = r->k[0]; if (r->op == BO::Sig && b->op == BO::Sel && b->k.size() == 1) { err(l, "%s target is out of range", what); throw CompileError{}; } err(l, "%s target must be a net or a static variable with constant selects", what); throw CompileError{}; }
    if (!isF && (s->flags & SF_NET)) { err(l, "procedural assign target must be a variable"); throw CompileError{}; } if (!isF && on && b->op != BO::Sig) warnAt(l, "procedural assign to a bit or part select is not standard (10.6.1)");
    CaTarget c{}; BX* q = b; i64 add0 = 0; while (q->op == BO::Sel) { add0 += q->n; q = q->k[0]; } lowerL(q)->loc(nullptr, c.l); if (b->op == BO::Sel) { c.l.lsb = (c.l.part ? c.l.lsb : 0) + add0; c.l.part = true; c.l.w = b->ty->w; } c.off = o; c.w = b->ty->w; f->t.push_back(c); };
  for (BX* b : t) { off -= b->ty->w; add(b, off); }
  if (!on) { Instr& i = emit(g, isF ? Op::Release : Op::Deassign, l); i.p = f; return; }
  BX* r = assignConv(bind(st->e2, g.sc, lv->ty), lv->ty, l); f->rhs = rd(g, r); if (usesFrame(r)) { err(l, "automatic variables cannot be used in %s", what); throw CompileError{}; } deps(r, f->deps); emit(g, isF ? Op::Force : Op::PAssign, l).p = f;
}

// ---------------------------------------------------------------- 저장과 읽기
static inline void changed(const Loc& l) { if (l.wl && *l.wl) wakeAll(*l.wl); }
void touch(const Loc& l) { if (l.sig) { if (l.sig->flags & (SF_SAMPLE | SF_VCD)) sigPre(l.sig); notifyAny(l.sig, l.leaf); } else changed(l); }
static void commit(const Loc& l, Value* v, V2 o, V2 n) {
  u64 ch = (o.a ^ n.a) | (o.b ^ n.b); if (l.sig && (l.sig->flags & SF_FORCE) && !l.dyn) { slowSet(l.sig, l.leaf, v, Value::mkInt(v->w, n.a, n.b)); return; } if (!ch) return;
  if (l.sig && (l.sig->flags & (SF_SAMPLE | SF_VCD))) sigPre(l.sig); v->a = n.a; v->b = n.b; if (l.dyn) touch(l); else if (l.sig) notify(l.sig, l.leaf, ch, o, n); else changed(l);
}
void missWarn(const Loc& l, const Value* v);
void storeV2(const Loc& l, V2 x, u32 w) {
  Value* v = l.v; if (!v) { if (l.miss) { Value q = Value::mkInt(w, x.a, x.b); missWarn(l, &q); } return; } if (l.utag) l.utag->a = l.un;
  if (v->k != VK::Int || v->w > 64) { u64 t[2] = {x.a, x.b}; storeInt(l, t, w); return; }
  V2 o{v->a, v->b}; if (!l.part) { commit(l, v, o, x); return; }
  u64 m = maskW(w); i64 s = l.lsb; if (s >= 64 || s <= -64) return; if (s >= 0) { m <<= s; x.a <<= s; x.b <<= s; } else { m >>= -s; x.a >>= -s; x.b >>= -s; } m &= maskW(v->w);
  if (l.cw) { u64 c = 0; for (u32 i = 0; i < 64; i++) if ((i64)i >= l.clo && (i64)i < l.clo + l.cw) c |= 1ull << i; m &= c; }
  commit(l, v, o, {(o.a & ~m) | (x.a & m), (o.b & ~m) | (x.b & m)});
}
void storeInt(const Loc& l, const u64* s, u32 w) {
  Value* v = l.v; if (!v) { if (l.miss) { Value q = Value::mkWide(w, s); missWarn(l, &q); } return; } if (l.utag) l.utag->a = l.un;
  if (v->k != VK::Int) { *v = Value::mkWide(w, s); touch(l); return; }
  if (v->w <= 64 && w <= 64) { storeV2(l, {s[0], s[1]}, w); return; }
  Value nv; if (!l.part) nv = Value::mkWide(w, s); else { nv = *v; if (l.cw) { u32 cw = (u32)l.cw; Value c = *v; wv::insert(c.words(), c.w, s, w, l.lsb); u64* t = WTMP(cw); wv::extract(t, cw, c.words(), c.w, l.clo); wv::insert(nv.words(), nv.w, t, cw, l.clo); } else wv::insert(nv.words(), nv.w, s, w, l.lsb); }
  if (l.sig && !l.dyn) { slowSet(l.sig, l.leaf, v, std::move(nv)); return; } if (wv::same(nv.words(), v->words(), v->w)) return; *v = std::move(nv); touch(l);
}
static u32 storeTree(const Loc& l, Value& d, Value& s, u32 leaf) {   // 고정 집합체는 제자리에 원소별로 쓴다
  if (d.k == VK::Agg && s.k == VK::Agg && (d.g->k == Agg::Fixed || d.g->k == Agg::Struct) && d.g->v.size() == s.g->v.size()) { u32 n = 0; for (size_t i = 0; i < d.g->v.size(); i++) n += storeTree(l, d.g->v[i], s.g->v[i], leaf + n); return n; }
  Loc q = l; q.v = &d; q.leaf = leaf; q.part = false;
  if (d.k == VK::Int && s.k == VK::Int && d.w == s.w) { storeInt(q, s.words(), s.w); return 1; }
  if (d.k == s.k && ((d.k == VK::Real && !memcmp(&d.r, &s.r, 8)) || (d.k == VK::Obj && d.o == s.o) || (d.k == VK::Str && d.str() == s.str()))) return 1;
  if (l.sig && !l.dyn) slowSet(l.sig, leaf, &d, std::move(s)); else { d = std::move(s); touch(q); } return 1;
}
struct QMiss { SrcLoc loc; const Type* at; bool ok; i64 k; size_t size; } gMiss;
void missWarn(const Loc& l, const Value* v) {
  const QMiss& m = *l.miss; if (gSoft) return; string x = v ? qVal(*v) + " was not added." : "the operation was skipped.", w = qType(m.at->el, true), n = qType(m.at->el, false);
  if (!m.ok) qWarn(m.loc, "cannot assign to an undefined queue<" + w + "> index. " + x); else if (m.k < 0) qWarn(m.loc, strf("cannot assign to a negative queue<%s> index (%lld). ", w.c_str(), (long long)m.k) + x);
  else if (m.at->maxSize >= 0 && m.k >= m.at->maxSize) qWarn(m.loc, strf("assigning to queue<%s>[%lld] is outside bound (%lld). ", n.c_str(), (long long)m.k, (long long)m.at->maxSize) + x); else qWarn(m.loc, strf("assigning to queue<%s>[%lld] is outside of size (%zu). ", n.c_str(), (long long)m.k, m.size) + x);
}
void storeVal(const Loc& l, Value&& v) { if (!l.v) { if (l.miss) missWarn(l, &v); return; } if (l.utag) l.utag->a = l.un; if (v.k == VK::Int && l.v->k == VK::Int) { storeInt(l, v.words(), v.w); return; } if (l.v->k == VK::None) { *l.v = std::move(v); return; } storeTree(l, *l.v, v, l.leaf); }
void loadVal(const Loc& l, Value& o) {
  if (!l.v) { o = Value::mkX(l.w ? l.w : 1); return; } if (!l.part) { o = *l.v; return; }
  u64* t = WTMP(l.w); wv::extract(t, l.w, l.v->words(), l.v->w, l.lsb); if (l.cw) for (u32 i = 0; i < l.w; i++) if (l.lsb + i < l.clo || l.lsb + i >= l.clo + l.cw) wv::setBit(t, l.w, i, 1, 1); o = Value::mkWide(l.w, t);
}
void ElemLx::loc(Frame* f, Loc& o) {
  i64 k; bool ok = i.get(f, k); b->loc(f, o); if (!o.v) return; Agg* g = o.v->g; o.w = w; if (at->k == Type::Fixed) { if (ok) k = at->pos(k); if (!ok || k < 0 || k >= (i64)g->v.size()) { o.v = nullptr; return; } o.leaf += (u32)k * at->el->leaves; o.v = &g->v[k]; return; }
  o.dyn = true; if (!ok || k < 0 || (u64)k > g->size() || ((u64)k == g->size() && (at->k != Type::Queue || (at->maxSize >= 0 && k >= at->maxSize)))) { if (at->k == Type::Queue) { gMiss = {loc_, at, ok, k, g->size()}; o.miss = &gMiss; } else if (!gSoft) rtWarn(loc_, "index %s is out of range of the %s (size %zu)", ok ? std::to_string(k).c_str() : "x", at->k == Type::Queue ? "queue" : "dynamic array", g->size()); o.v = nullptr; return; }
  if ((u64)k == g->size()) { if (gNoMake) { o.v = nullptr; return; } g->v.push_back(defVal(at->el)); }   // 제약 풀이기가 자리만 알아볼 때는 큐를 늘리지 않는다(q[size]는 범위 밖이다)
  o.v = &g->v[g->head + k];
}
void AssocLx::loc(Frame* f, Loc& o) {
  Value q; const Value* kv = k->evp(f, q); if (kv == &q ? false : true) { q = *kv; kv = &q; } b->loc(f, o); if (!o.v) return; o.w = w; o.dyn = true; if (kv->k == VK::Int && kv->hasX()) { rtWarn(loc_, "associative array index has x or z"); o.v = nullptr; return; }
  auto& m = *o.v->g->m; AKey key = mkKey(*kv, at->key); auto it = m.find(key); if (it == m.end()) { if (gNoMake) { o.v = nullptr; return; } Agg* g = o.v->g; it = m.emplace(std::move(key), g->dflt ? *g->dflt : defVal(at->el)).first; if (kv->k == VK::Obj && kv->o) kv->o->ref++; touch(o); } o.v = &it->second;
}

// ---------------------------------------------------------------- 이벤트 대기
static vector<DynWait*> dynPool, dynDead;
static u8 lsbOf(const Value& v) { V2 b = wv::bit(v.words(), v.w, 0); return (u8)(b.a | b.b << 1); }
bool EvItem::hit(Frame* f, Value& last) {
  Value nv; e->evv(f, nv); bool h;
  if (edge && nv.k == VK::Int) { Sens t{}; t.edge = edge; u8 a = lsbOf(last), b = lsbOf(nv); h = edgeHit(t, {(u64)(a & 1), (u64)(a >> 1)}, {(u64)(b & 1), (u64)(b >> 1)}); } else h = valEq(last, nv, true) != 1;
  last = std::move(nv); return h && (!iff || (iff->ev(f).a & ~iff->ev(f).b & 1));
}
static void wakeList(vector<ThreadRef>& w) { if (w.size() == 1) { ThreadRef r = w[0]; w.clear(); wake(r); return; } vector<ThreadRef> t; t.swap(w); for (auto& r : t) wake(r); if (w.empty()) { t.clear(); w.swap(t); } }
void EvItem::fire() { if (c->waiting.empty()) return; if (simple) { if (iff) { V2 v = iff->ev(nullptr); if (!v.a || v.b) return; } wakeList(c->waiting); return; } if (hit(nullptr, last)) wakeList(c->waiting); }
void EvCtl::fire() { if (!waiting.empty()) wakeList(waiting); }
void EvCtl::registerStatic() { if (registered) return; registered = true; for (auto* it : items) for (auto& d : it->deps) addDep(d, it, it->simple ? it->edge : 0); for (auto& d : deps) addDep(d, this); }
void waitRef(vector<ThreadRef>& v, Thread* t) { if (v.size() > 32 && v.size() == v.capacity()) v.erase(std::remove_if(v.begin(), v.end(), [](const ThreadRef& r) { return !r.ok(); }), v.end()); v.push_back({t, t->gen}); }
static void dynReg(DynWait* d, const Dep& x) {
  auto list = [&](WaitList** wl) { if (!*wl) *wl = new WaitList; (*wl)->w.push_back(d); d->lists.push_back(wl); };
  if (x.sig) { addDep(x, d); d->sigs.push_back(x.sig); return; }
  gSoft = true; try { if (x.obj) { Value v; const Value* p = x.obj->evp(d->f, v); if (p->o) { d->holds.push_back(Value::mkObj(p->o)); list(&p->o->waiters); } } else { Loc l; x.lx->loc(d->f, l); if (l.sig) { Dep q; q.sig = l.sig; q.l0 = l.leaf; q.l1 = l.leaf + (l.v && l.v->k == VK::Agg ? 1u << 20 : 0); addDep(q, d); d->sigs.push_back(l.sig); } else if (l.wl) { if (l.hold) d->holds.push_back(Value::mkObj(l.hold)); list(l.wl); } } } catch (NullSoft&) {} gSoft = false;
}
static void dynRegAll(DynWait* d) { for (auto& x : d->ctl->deps) dynReg(d, x); for (auto* it : d->ctl->items) { for (auto& x : it->deps) dynReg(d, x); if (it->isEvent) { Value v; gSoft = true; try { const Value* p = it->e->evp(d->f, v); if (p->o) { Dep x; x.obj = it->e; gSoft = false; dynReg(d, x); } } catch (NullSoft&) {} gSoft = false; } } }
static u64 evCount(EvItem* it, Frame* f) { u64 c = 0; gSoft = true; try { Value v; const Value* p = it->e->evp(f, v); if (p->o) c = ((EventObj*)p->o)->count; } catch (NullSoft&) {} gSoft = false; return c; }
static void softVal(EvItem* it, Frame* f, Value& o) { gSoft = true; try { it->e->evv(f, o); } catch (NullSoft&) { o.clear(); } gSoft = false; }
static void dynStart(EvCtl* c, Thread* t, Frame* f) {
  DynWait* d; if (dynPool.empty()) d = new DynWait; else { d = dynPool.back(); dynPool.pop_back(); } d->ctl = c; d->t = {t, t->gen}; d->f = f; retain(f); d->dead = false; t->dyn = d; d->last.resize(c->items.size()); d->cnt.assign(c->items.size(), 0);
  for (size_t i = 0; i < c->items.size(); i++) if (c->items[i]->isEvent) d->cnt[i] = evCount(c->items[i], f); else softVal(c->items[i], f, d->last[i]); dynRegAll(d);
}
void DynWait::detach() { for (Signal* s : sigs) delSens(s, this); sigs.clear(); for (WaitList** l : lists) if (*l) { auto& w = (*l)->w; w.erase(std::remove(w.begin(), w.end(), (Waiter*)this), w.end()); } lists.clear(); holds.clear(); }
static void dynEnd(Thread* t) { DynWait* d = t->dyn; if (!d) return; t->dyn = nullptr; if (d->dead) return; d->dead = true; d->detach(); d->last.clear(); release(d->f); d->f = nullptr; dynDead.push_back(d); }
void DynWait::fire() {
  if (dead || !t.ok()) return; if (!ctl->deps.empty() || ctl->items.empty()) { wake(t); return; }
  bool h = false, dynamic = false; for (size_t i = 0; i < ctl->items.size() && !h; i++) { EvItem* it = ctl->items[i]; if (it->isEvent) { u64 n = evCount(it, f); if (n != cnt[i]) { cnt[i] = n; h = !it->iff || (it->iff->ev(f).a & 1 && !it->iff->ev(f).b); } dynamic = true; } else { for (auto& x : it->deps) if (!x.sig) dynamic = true; gSoft = true; try { h = it->hit(f, last[i]); } catch (NullSoft&) { last[i].clear(); } gSoft = false; } }
  if (h) { wake(t); return; } if (dynamic) { detach(); dynRegAll(this); }
}
void triggerEvent(EventObj* e) { if (!e) return; e->trigTime = sim.now; e->count++; if (!e->waiting.empty()) wakeList(e->waiting); if (e->waiters) wakeAll(e->waiters); }

// ---------------------------------------------------------------- 프레임과 스레드
Frame* newFrame(FrameInfo* fi, Frame* up, ClassObj* self) {
  Frame* f; if (!fi->pool.empty()) { f = fi->pool.back(); fi->pool.pop_back(); } else { f = (Frame*)calloc(1, sizeof(Frame) + sizeof(Value) * fi->n); f->n = fi->n; }
  f->ref = 1; f->up = up; retain(up); f->self = self; if (self) self->ref++; else if (up) { f->self = up->self; if (f->self) f->self->ref++; } f->fi = fi; f->waiters = nullptr; return f;
}
void freeFrame(Frame* f) {
  Frame* u = f->up; for (u32 i = 0; i < f->n; i++) f->s[i].clear(); if (f->self) { ClassObj* o = f->self; f->self = nullptr; if (--o->ref == 0) delete o; } if (f->waiters) { delete f->waiters; f->waiters = nullptr; } f->up = nullptr; f->fi->pool.push_back(f); release(u);
}
Thread* newThread(Code* c, u32 pc, Frame* f, Thread* parent) {
  Thread* t; if (!sim.threadPool.empty()) { t = sim.threadPool.back(); sim.threadPool.pop_back(); u32 g = t->gen; vector<CallRec> cv; cv.swap(t->x.calls); *t = Thread(); cv.clear(); t->x.calls.swap(cv); t->gen = g; } else t = new Thread;
  t->x.c = c; t->x.pc = pc; t->x.f = f; t->startPc = t->waitPc = pc; t->startCode = c; t->scope = c->scope; t->allNext = sim.all; if (sim.all) sim.all->allPrev = t; sim.all = t;
  if (parent) { t->parent = parent; t->region = parent->region; t->nextSib = parent->firstChild; if (parent->firstChild) parent->firstChild->prevSib = t; parent->firstChild = t; parent->nChild++; } return t;
}
void startThread(Thread* t) { (t->region ? sim.react : sim.active).push({t, t->gen, true}); }
bool wake(ThreadRef r) { Thread* t = r.t; if (t->gen != r.gen) return false; t->gen++; if (t->dyn) dynEnd(t); if (t->susp) { t->pendingWake = true; return true; } (t->region ? sim.react : sim.active).push({t, t->gen, true}); return true; }
static void unlinkChild(Thread* t) { Thread* p = t->parent; if (!p) return; if (t->prevSib) t->prevSib->nextSib = t->nextSib; else p->firstChild = t->nextSib; if (t->nextSib) t->nextSib->prevSib = t->prevSib; if (!t->adopted) { if (--p->nChild == 0 && p->waitFork) { p->waitFork = false; wake({p, p->gen}); } } t->parent = t->prevSib = t->nextSib = nullptr; }
void threadDone(Thread* t, TS how) {
  t->gen++; if (t->dyn) dynEnd(t); t->st = how;
  Thread* p = t->parent; for (Thread *c = t->firstChild, *n; c; c = n) { n = c->nextSib; c->prevSib = c->nextSib = nullptr; c->adopted = true; c->parent = p; if (p) { c->nextSib = p->firstChild; if (p->firstChild) p->firstChild->prevSib = c; p->firstChild = c; } } t->firstChild = nullptr; t->nChild = 0; unlinkChild(t);
  if (ForkRec* r = t->fork) { t->fork = nullptr; if (--r->left == 0) wake({r->parent, r->gen}); if (--r->refs == 0) delete r; }
  if (t->allPrev) t->allPrev->allNext = t->allNext; else sim.all = t->allNext; if (t->allNext) t->allNext->allPrev = t->allPrev; t->allPrev = t->allNext = nullptr;
  Frame* f = t->x.f; t->x.f = nullptr; for (auto& c : t->x.calls) release(c.f); t->x.calls.clear(); if (t->x.ret) { release(t->x.ret); t->x.ret = nullptr; } release(f);
  if (ProcObj* o = t->proc) { t->proc = nullptr; o->t = nullptr; o->last = how; o->rng = t->rng; vector<ThreadRef> w; w.swap(o->waiting); for (auto& r : w) wake(r); if (o->waiters) wakeAll(o->waiters); Value h = std::move(o->obj); o->obj = Value(); if (--o->ref == 0) delete o; }
  if (t != sim.cur) sim.threadPool.push_back(t);
}
void killThread(Thread* t) { threadDone(t, TS::Killed); }
void killTree(Thread* t, bool self) { while (t->firstChild) { Thread* c = t->firstChild; if (c == sim.cur) { if (!c->nextSib) break; c = c->nextSib; } killTree(c, true); } if (self) killThread(t); }

// ---------------------------------------------------------------- disable
static void popFrames(Exec& x, FrameInfo* fi) { while (x.f && x.f->fi != fi) { Frame* u = x.f->up; retain(u); release(x.f); x.f = u; } }
static bool curKilled = false;   // 실행 중인 스레드가 스스로를 끝냈는지
static void killWaited(Thread* t) { if (sim.cur == t) return; vector<Thread*> v; for (Thread* c = t->firstChild; c; c = c->nextSib) if (c->fork && c->fork->parent == t && c->fork->gen == t->gen) v.push_back(c); for (Thread* c : v) if (c != sim.cur) { c->fork->gen = ~0u; killTree(c, true); } else c->fork->gen = ~0u; }
static void doDisable(DisableTgt* d, Thread* cur, Exec& cx, u32 curPc) {
  vector<ThreadRef> all; for (Thread* t = sim.all; t; t = t->allNext) all.push_back({t, t->gen});
  const BlockRange* br = nullptr; Code* bc = nullptr; if (d->block) { auto it = gElab->blockCode.find(d->block); if (it == gElab->blockCode.end()) return; bc = it->second; for (auto& r : bc->blocks) if (r.key == d->block) br = &r; if (!br) return; }
  auto in = [&](Code* c, u32 pc) { return c == bc && pc >= br->start && pc < br->end; };
  for (auto& r : all) { Thread* t = r.t; if (t->st == TS::Finished || t->st == TS::Killed || !t->x.c) continue; if (!r.ok() && t != cur) continue; Exec& x = t->x; u32 pc = t == cur ? curPc : t->waitPc;
    if (br && t->parent && in(t->startCode, t->startPc) && !(t->startPc == br->start && !t->fork && !t->parent)) { if (t == cur) curKilled = true; else killThread(t); continue; }
    int lv = -1; size_t n = x.calls.size();   // 가장 바깥 활성 위치
    for (size_t k = 0; k <= n; k++) { Code* c = k < n ? x.calls[k].c : x.c; u32 p = k < n ? x.calls[k].pc - 1 : pc; if (br ? in(c, p) : (c == d->fn->code && k > 0)) { lv = (int)k; break; } }
    if (lv < 0) continue; killWaited(t); if (t != cur) { t->gen++; if (t->dyn) dynEnd(t); }
    if (br) { if ((size_t)lv < n) { release(x.f); for (size_t k = n; k-- > (size_t)lv + 1;) release(x.calls[k].f); x.c = x.calls[lv].c; x.f = x.calls[lv].f; x.calls.resize(lv); } popFrames(x, br->fi); x.pc = br->end; }
    else { Frame* cf = (size_t)lv < n ? x.calls[lv].f : x.f; if ((size_t)lv < n) { release(x.f); for (size_t k = n; k-- > (size_t)lv + 1;) release(x.calls[k].f); } CallRec& cr = x.calls[lv - 1]; while (cf->fi != d->fn->fi) { Frame* u = cf->up; retain(u); release(cf); cf = u; } x.ret = cf; x.c = cr.c; x.pc = cr.pc; x.f = cr.f; x.calls.resize(lv - 1); }
    if (t != cur) startThread(t); }
  (void)cx;
}

// ---------------------------------------------------------------- 함수 호출
Scope* vifSub(Obj* o, Atom name, SrcLoc loc) { Scope* s = (Scope*)o; Symbol* y = gElab->findIn(s, name); if (!y || !y->scope) { rtFatal("%s: '%s' not found in the interface", locStr(loc).c_str(), name->c_str()); } return y->scope; }
Frame* CallEx::enter(Frame* f, FuncInfo*& tgt, ClassObj* obj) {
  tgt = fn; Value sv; ClassObj* so = obj;
  if (self && !obj) { const Value* p = self->evp(f, sv); if (p->k != VK::Obj || (!p->o && (virt || vifName || nn))) nullDeref(loc); if (p != &sv) sv = *p; if (vifName) { Scope* s = (Scope*)sv.o; Symbol* y = gElab->findIn(s, vifName); if (!y || y->k != Symbol::Func) rtFatal("%s: method '%s' not found in the interface", locStr(loc).c_str(), vifName->c_str()); tgt = y->fn; } else { so = (ClassObj*)sv.o; if (virt && fn->vidx >= 0) tgt = so->cls->vt[fn->cls->decl->isInterface ? so->cls->vidx.at(fn->name) : fn->vidx]; } }
  if (!tgt->compiled && !tgt->compiling) { gElab->compileFn(tgt); if (diag.errors) rtFatal("compilation of '%s' failed", tgt->name->c_str()); }
  if (!tgt->code && !tgt->native) rtFatal("%s: '%s' has no body", locStr(loc).c_str(), tgt->name->c_str());
  Frame* c = newFrame(tgt->fi, nullptr, tgt->isStatic || !tgt->cls ? nullptr : so);
  if (nest) { vector<Value> v(args.size()); for (size_t j = 0; j < args.size(); j++) if (args[j].in) args[j].in->evv(f, v[j]);   // 인자 안에서 같은 static 함수를 부를 수 있어 먼저 다 계산한다
    for (size_t j = 0; j < args.size(); j++) if (args[j].in) { Loc l; Signal* q = tgt->args[j].sym->sig; l.sig = q; l.v = &q->v; l.w = args[j].ty->w; storeVal(l, std::move(v[j])); } return c; }
  for (size_t j = 0; j < args.size(); j++) { CallArg& a = args[j]; Symbol* y = tgt->args[j].sym;
    if (a.dir == ast::Dir::Ref || a.dir == ast::Dir::ConstRef) { auto* r = new RefObj; r->otype = OT_OTHER; r->ty = a.aty; if (a.out) { a.out->loc(f, r->l); if (r->l.hold) r->holdV = Value::mkObj(r->l.hold); } else { a.in->evv(f, r->holdV); r->l.v = &r->holdV; r->l.w = a.ty->w; } c->s[a.slot] = Value::mkObj(r); continue; }
    if (!a.in) continue; if (y && y->sig) { Value v; a.in->evv(f, v); Loc l; l.sig = y->sig; l.v = &y->sig->v; l.w = a.ty->w; storeVal(l, std::move(v)); }
    else if (a.ty->bits() && a.ty->w <= 64) { V2 v = a.in->ev(f); setInt(c->s[a.slot], a.ty->w, v); } else { Value v; a.in->evv(f, v); c->s[a.slot] = std::move(v); } }
  return c;
}
void CallEx::leave(Frame* f, Frame* c, FuncInfo* tgt) {
  for (size_t j = 0; j < args.size(); j++) { CallArg& a = args[j]; if (!a.targets) continue; Symbol* y = tgt->args[j].sym; (*a.targets)[0].hold->v = y && y->sig ? y->sig->v : c->s[a.slot]; Value v; a.outConv->evv(f, v);
    for (size_t k = 1; k < a.targets->size(); k++) { OutT& o = (*a.targets)[k]; if (o.ev) { u64 t[1] = {0}; wv::extract(t, 8, v.words(), v.w, o.off); o.hold->v = Value::mkInt(8, t[0] & 0xff); Value x; o.ev->evv(f, x); continue; } Loc l; o.l->loc(f, l); if (a.targets->size() == 2) storeVal(l, std::move(v)); else { u64* t = WTMP(o.w); wv::extract(t, o.w, v.words(), v.w, o.off); if (o.two) toTwo(t, o.w); storeInt(l, t, o.w); } } }
}
void CallEx::evv(Frame* f, Value& o) { FuncInfo* t; Frame* c = enter(f, t); callFunction(t, c); leave(f, c, t); if (ret && ret->k != Type::Void) { if (t->retSym && t->retSym->sig) o = t->retSym->sig->v; else o = std::move(c->s[t->args.size()]); } else o.clear(); release(c); }
V2 CallEx::ev(Frame* f) { FuncInfo* t; Frame* c = enter(f, t); callFunction(t, c); leave(f, c, t); V2 r = t->retSym && t->retSym->sig ? t->retSym->sig->v.v2() : c->s[t->args.size()].v2(); release(c); return r; }
static void exec(Thread* t, Exec& x, bool nested);
static bool cutThread = false, dieNow = false;   // cutThread: $finish 뒤에 system task를 실행한 스레드는 거기서 멈춘다. dieNow: 실행 중인 스레드가 kill()된 것
void killSelf() { cutThread = dieNow = true; }
void callFunction(FuncInfo* fn, Frame* f) {
  if (fn->native) { fn->native(sim.cur, f, &f->s[fn->args.size()]); return; } if (++sim.depth > 200000) rtFatal("function '%s' recursion is too deep", fn->name->c_str());
  Exec x; x.c = fn->code; x.f = f; retain(f); exec(sim.cur, x, true); release(x.f); sim.depth--;
}

// ---------------------------------------------------------------- 명령 실행
static bool caseMatch(const CaseInfo* c, const u64* x, const u64* y) {
  u32 n = nW(c->w); for (u32 i = 0; i < n; i++) { u64 d = (x[i] ^ y[i]) | (x[n + i] ^ y[n + i]); if (c->kind == T::kw_casez) d &= ~((~x[i] & x[n + i]) | (~y[i] & y[n + i])); else if (c->kind == T::kw_casex) d &= ~(x[n + i] | y[n + i]); if (d) return false; } return true;
}
static int doCase(const CaseInfo* c, Frame* f) {
  if (c->w <= 64) { V2 v = c->e->ev(f); if (!c->dense.empty()) return v.b ? c->dflt : c->dense[v.a]; if (c->useTab) { if (v.b) return c->dflt; auto it = c->tab.find(v.a); return it == c->tab.end() ? c->dflt : it->second; }
    u64 x[2] = {v.a, v.b}; for (auto& i : c->it) { V2 k = i.isConst ? i.c : i.e->ev(f); u64 y[2] = {k.a, k.b}; if (caseMatch(c, x, y)) return i.target; } return c->dflt; }
  u64 *x = WTMP(c->w), *y = WTMP(c->w); c->e->evw(f, x); for (auto& i : c->it) { i.e->evw(f, y); if (caseMatch(c, x, y)) return i.target; } return c->dflt;
}
NbaBig* Sim::big() { if (bigPool.empty()) return new NbaBig; NbaBig* b = bigPool.back(); bigPool.pop_back(); b->l = Loc(); return b; }
static vector<NbaRec>& nbaQ(Ex* d, Frame* f) { bool re = sim.region && true; if (d) { double r = d->evr(f); Slot* s = sim.at(sim.now + (u64)r); return re ? s->renba : s->nba; } return re ? sim.renba : sim.nba; }
static u64 delayTicks(Ex* e, Frame* f, Scope* sc) { return scaleDelay(Value::mkReal(e->evr(f)), true, sc); }
static void exec(Thread* t, Exec& x, bool nested);
static void doFork(Thread* t, Exec& x, const Instr& i, Frame* f, bool& block) {
  auto* k = (ForkInfo*)i.p; ForkRec* r = nullptr; int n = (int)k->br.size(); block = false; if (k->kind != T::kw_join_none && n) { r = new ForkRec{k->kind == T::kw_join_any ? 1 : n, t, t->gen, n}; block = true; }
  for (auto& b : k->br) { Frame* nf = newFrame(b.fi, f, nullptr); Thread* c = newThread(x.c, b.pc, nf, t); if (!t) c->region = (u8)sim.region; c->fork = r; if (!(i.fl & 2)) { startThread(c); continue; }
    Thread* cur = sim.cur; bool ct = cutThread; sim.cur = c; c->st = TS::Running; cutThread = false; exec(c, c->x, false); cutThread = ct; sim.cur = cur; if (c->st == TS::Finished || c->st == TS::Killed) sim.threadPool.push_back(c); else c->st = TS::Waiting; }   // a <= @(ev) b: 문장이 실행될 때 바로 기다리기 시작한다
}
static void exec(Thread* t, Exec& x, bool nested) {
  Frame* f = x.f; const Instr* base = x.c->i.data(); u32 pc = x.pc;
#define SUSPEND(p) do { t->waitPc = (u32)(&i - base); x.pc = (p); x.f = f; return; } while (0)
#define RELOAD() do { f = x.f; base = x.c->i.data(); pc = x.pc; } while (0)
  for (;;) {
    const Instr& i = base[pc++]; sim.stInstr++;
    switch (i.op) {
      case Op::Jmp: if (cutThread) goto stop; pc = (u32)i.t; break;
      case Op::JF: { V2 v = i.e->ev(f); if (!v.a || v.b) pc = (u32)i.t; break; }
      case Op::JT: { V2 v = i.e->ev(f); if (v.a && !v.b) pc = (u32)i.t; break; }
      case Op::AsgSig64: setSig((Signal*)i.p, i.e->ev(f)); break;
      case Op::AsgLoc: { V2 v = i.e->ev(f); Value& s = f->s[i.t]; if (f->waiters) { V2 o = s.v2(); setInt(s, i.w, v); if (o.a != v.a || o.b != v.b) wakeAll(f->waiters); } else setInt(s, i.w, v); break; }
      case Op::Asg: { Loc l; if (i.w <= 64) { V2 v = i.e->ev(f); i.l->loc(f, l); storeV2(l, v, i.w); } else { u64* d = WTMP(i.w); i.e->evw(f, d); i.l->loc(f, l); storeInt(l, d, i.w); } break; }
      case Op::AsgVal: { Value v; i.e->evv(f, v); Loc l; i.l->loc(f, l); storeVal(l, std::move(v)); break; }
      case Op::AsgOp: { Loc l; i.l->loc(f, l); Loc* sv = gLhs; gLhs = &l; Value v; i.e->evv(f, v); gLhs = sv; storeVal(l, std::move(v)); break; }
      case Op::AsgMulti: { u64* d = WTMP(i.w); i.e->evw(f, d); for (auto& p : ((MultiAsg*)i.p)->p) { u64* s = WTMP(p.w); wv::extract(s, p.w, d, i.w, p.off); if (p.two) toTwo(s, p.w); Loc l; p.l->loc(f, l); storeInt(l, s, p.w); } break; }
      case Op::NbaSig64: { V2 v = i.e->ev(f); (sim.region ? sim.renba : sim.nba).push_back({(Signal*)i.p, v, nullptr}); break; }
      case Op::Nba: { NbaBig* b = sim.big(); if (i.fl) { if (i.w <= 64) { V2 v = i.e->ev(f); setInt(b->v, i.w, v); } else { u64* d = WTMP(i.w); i.e->evw(f, d); b->v = Value::mkWide(i.w, d); } } else i.e->evv(f, b->v); i.l->loc(f, b->l); if (b->l.hold) b->l.hold->ref++; if (i.e2) { u64 d = delayTicks(i.e2, f, x.c->scope); if (d) { Slot* s = sim.at(sim.now + d); (sim.region ? s->renba : s->nba).push_back({nullptr, {}, b}); break; } } nbaQ(nullptr, f).push_back({nullptr, {}, b}); break; }
      case Op::NbaMulti: { u64* d = WTMP(i.w); i.e->evw(f, d); u64 dl = i.e2 ? delayTicks(i.e2, f, x.c->scope) : 0; Slot* sl = dl ? sim.at(sim.now + dl) : nullptr; for (auto& p : ((MultiAsg*)i.p)->p) { u64* s = WTMP(p.w); wv::extract(s, p.w, d, i.w, p.off); if (p.two) toTwo(s, p.w); NbaBig* b = sim.big(); b->v = Value::mkWide(p.w, s); p.l->loc(f, b->l); if (b->l.hold) b->l.hold->ref++; (sl ? (sim.region ? sl->renba : sl->nba) : sim.region ? sim.renba : sim.nba).push_back({nullptr, {}, b}); } break; }
      case Op::Eval: { if (i.e->w && i.e->w <= 64) i.e->ev(f); else { Value v; i.e->evv(f, v); } if (cutThread) goto stop; if (t && t->susp && !nested) { t->pendingWake = true; SUSPEND(pc); } break; }
      case Op::Hold: { Value v; i.e->evv(f, v); *(Value*)i.p = std::move(v); break; }
      case Op::Delay: { u64 d; if (i.fl) d = (u64)i.p; else { Value v; i.e->evv(f, v); d = scaleDelay(v, i.w, (Scope*)i.p); } if (!d) (t->region ? sim.reinact : sim.inactive).push({t, t->gen, true}); else { if (sim.now + d >= sim.now) { Slot* s = sim.at(sim.now + d); (t->region ? s->react : s->active).push({t, t->gen, true}); } } SUSPEND(pc); }
      case Op::WaitEv: {
        EvCtl* c = (EvCtl*)i.p; if (c->isStatic) { if (c->waiting.empty()) for (auto* it : c->items) if (!it->simple) it->e->evv(f, it->last); waitRef(c->waiting, t); SUSPEND(pc); }
        if (c->onlyEvent) { Value v; const Value* p = c->items[0]->e->evp(f, v); if (p->o) waitRef(((EventObj*)p->o)->waiting, t); } else dynStart(c, t, f); SUSPEND(pc); }
      case Op::InitSlot: { Value& s = f->s[i.t]; if (i.e) { if (i.e->w && i.e->w <= 64) setInt(s, i.e->w, i.e->ev(f)); else { Value v; i.e->evv(f, v); s = std::move(v); } } else if (i.fl) s = defVal((const Type*)i.e2); else s = *(const Value*)i.p; break; }
      case Op::PushFrame: { Frame* n = newFrame((FrameInfo*)i.p, f, nullptr); release(f); f = n; break; }
      case Op::RandSeq: pc = rsOp(i, f, pc); break;
      case Op::PopFrame: { Frame* u = f->up; retain(u); release(f); f = u; break; }
      case Op::Case: pc = (u32)doCase((CaseInfo*)i.p, f); break;
      case Op::RepInit: { Value v; i.e->evv(f, v); i64 n = v.hasX() ? 0 : v.toI64(i.fl); if (i.fl && n < 0) n = 0; setInt(f->s[i.t], 64, {(u64)n, 0}); break; }
      case Op::RepTest: { Value& s = f->s[i.t]; if (!s.a) pc = (u32)i.t2; else s.a--; break; }
      case Op::Call: { CallEx* c = (CallEx*)i.p; FuncInfo* tg; Frame* nf = c->enter(f, tg); if (x.calls.size() > 1000000) rtFatal("task '%s' recursion is too deep", tg->name->c_str()); x.calls.push_back({x.c, pc, f, tg}); if (tg->native) { x.calls.pop_back(); tg->native(t, nf, nullptr); x.ret = nf; break; } x.c = tg->code; f = nf; base = x.c->i.data(); pc = 0; break; }
      case Op::Ret: { if (x.calls.empty()) { x.f = f; if (nested) return; threadDone(t, TS::Finished); return; } while (f->fi != x.c->fi) { Frame* u = f->up; retain(u); release(f); f = u; } CallRec r = x.calls.back(); x.calls.pop_back(); x.ret = f; x.c = r.c; f = r.f; base = x.c->i.data(); pc = r.pc; break; }
      case Op::CallRet: { CallEx* c = (CallEx*)i.p; Frame* r = x.ret; x.ret = nullptr; FuncInfo* tg = c->fn; if (c->vifName || c->virt) { for (Symbol* y : {(Symbol*)nullptr}) (void)y; if (c->vifName) { Value v; const Value* p = c->self->evp(f, v); if (p->o) if (Symbol* y = gElab->findIn((Scope*)p->o, c->vifName)) tg = y->fn; } } c->leave(f, r, tg); release(r); break; }
      case Op::Sys: { if (!gElab->running) break; SysTask* s = (SysTask*)i.p; x.pc = pc; x.f = f; int r = s->run(f, t); if (r == 1) SUSPEND(pc); if (r == 2) SUSPEND(pc - 1); if (r == 3) goto stop; if (sim.finished) cutThread = true; if (cutThread) goto stop; break; }
      case Op::Fork: { bool b; x.f = f; doFork(t, x, i, f, b); pc = (u32)i.t; if (b) SUSPEND(pc); break; }
      case Op::ForkEnd: case Op::End: x.f = f; threadDone(t, TS::Finished); return;
      case Op::WaitFork: if (t->nChild) { t->waitFork = true; SUSPEND(pc); } break;
      case Op::DisableFork: if (t) killTree(t, false); break;
      case Op::Disable: { x.pc = pc; x.f = f; curKilled = false; if (nested) { if (!t) break; Exec sv = t->x; doDisable((DisableTgt*)i.p, t, x, t->waitPc); break; } doDisable((DisableTgt*)i.p, t, x, pc - 1); if (curKilled) { threadDone(t, TS::Killed); return; } RELOAD(); break; }
      case Op::Trigger: { Value v; const Value* p = i.e->evp(f, v); triggerEvent((EventObj*)p->o); break; }
      case Op::NbTrigger: { Value v; i.e->evv(f, v); auto fn = [v] { triggerEvent((EventObj*)v.o); }; u64 d = i.e2 ? delayTicks(i.e2, f, (Scope*)i.p) : 0; if (d) sim.at(sim.now + d)->nbaFns.push_back(fn); else (sim.region ? sim.reNbaFns : sim.nbaFns).push_back(fn); break; }
      case Op::Force: case Op::PAssign: { auto* s = (ForceStmt*)i.p; s->on = true; if (!s->reg) { s->reg = true; for (auto& d : s->deps) if (d.sig) addDep(d, s); } s->apply(true); break; }
      case Op::Release: releaseTargets(((ForceStmt*)i.p)->t, true); break;
      case Op::Deassign: releaseTargets(((ForceStmt*)i.p)->t, false); break;
      case Op::UniqueFail: rtWarn(i.loc, "value is unhandled for priority or unique case statement\n         Time: %llu  Scope: %s", (unsigned long long)sim.now, hierName((Scope*)i.p).c_str()); break;
      case Op::Func: (*(std::function<void(Frame*)>*)i.p)(f); break;
      case Op::Nop: break;
      default: rtFatal("internal: unknown instruction %d", (int)i.op);
    }
    if (nested && cutThread) { x.f = f; return; }
  }
stop: x.pc = pc; x.f = f; if (!nested && t && !sim.finished) { TS how = dieNow ? TS::Killed : TS::Finished; dieNow = false; threadDone(t, how); }
}

// ---------------------------------------------------------------- 시각 진행
Slot* Sim::at(u64 t) {
  if (lastSlot && lastSlot->t == t) return lastSlot; auto it = wheel.lower_bound(t); if (it != wheel.end() && it->first == t) return lastSlot = it->second;
  Slot* s; if (slotPool.empty()) s = new Slot; else { s = slotPool.back(); slotPool.pop_back(); } s->t = t; wheel.emplace_hint(it, t, s); return lastSlot = s;
}
void Sim::later(Runnable* r, u64 d) { if (!d) { active.push({r, 0, false}); return; } at(now + d)->active.push({r, 0, false}); }
void Sim::finish(int code) { finished = true; if (code > exitCode) exitCode = code; }
void Sim::drain(Queue& q) {   // afterFinish: $finish 뒤에도 끝나지 않는 시각을 끊는다
  while (!q.empty() && !halt) {
    QItem e = q.pop(); stEvents++; if (finished && ++afterFinish > 20000000) { halt = true; return; } if (!e.isT) { ((Runnable*)e.p)->run(); continue; }
    Thread* t = (Thread*)e.p; if (t->gen != e.gen) continue; if (t->susp) { t->pendingWake = true; continue; }
    cur = t; t->st = TS::Running; cutThread = false; exec(t, t->x, false); cutThread = false; cur = nullptr; if (t->st == TS::Finished || t->st == TS::Killed) threadPool.push_back(t); else t->st = TS::Waiting;
    if (!dynDead.empty()) { for (auto* d : dynDead) dynPool.push_back(d); dynDead.clear(); } }
}
void Sim::applyNba(vector<NbaRec>& q) {
  nbaRun.swap(q); stNba += nbaRun.size(); for (size_t i = 0; i < nbaRun.size(); i++) { NbaRec r = nbaRun[i]; if (!r.big) { setSig(r.s, r.v); continue; } storeVal(r.big->l, std::move(r.big->v)); if (Obj* o = r.big->l.hold) if (--o->ref == 0) delete o; r.big->v.clear(); bigPool.push_back(r.big); } nbaRun.clear();
}
static void runFns(vector<std::function<void()>>& v) { vector<std::function<void()>> t; t.swap(v); for (auto& f : t) f(); }
void Sim::runSlot() {
  for (;;) {
    for (;;) { region = 0; drain(active); if (halt) return; deltas++; if (!inactive.empty()) { active.take(inactive); continue; } if (!nba.empty() || !nbaFns.empty()) { if (!nba.empty()) applyNba(nba); if (!nbaFns.empty()) runFns(nbaFns); continue; } if (!observed.empty()) { runFns(observed); continue; } break; }
    if (react.empty() && reinact.empty() && renba.empty() && reNbaFns.empty()) return;
    for (;;) { region = 1; drain(react); if (halt) return; deltas++; if (!reinact.empty()) { react.take(reinact); continue; } if (!renba.empty() || !reNbaFns.empty()) { if (!renba.empty()) applyNba(renba); if (!reNbaFns.empty()) runFns(reNbaFns); continue; } break; } region = 0; }
}
void Sim::runAll() {
  for (;;) {
    runSlot(); if (halt) break; if (!postponed.empty()) runFns(postponed); for (auto& f : stepEnd) f(); if (finished || wheel.empty()) break;
    auto it = wheel.begin(); Slot* s = it->second; wheel.erase(it); if (lastSlot == s) lastSlot = nullptr; now = s->t; active.take(s->active); inactive.take(s->inactive); react.take(s->react); nba.swap(s->nba); renba.swap(s->renba); nbaFns.swap(s->nbaFns); if (!s->fns.empty()) runFns(s->fns); slotPool.push_back(s); }
}
void resolveVif(Obj* o, Atom name, const Type* ty, Loc& l, SrcLoc loc) {   // 가상 인터페이스 멤버 -> 실제 신호 위치
  Scope* s = (Scope*)o; Symbol* y = gElab->findIn(s, name); if (!y || !y->sig) rtFatal("%s: '%s' not found in interface '%s'", locStr(loc).c_str(), name->c_str(), hierName(s).c_str()); BX b{}; b.op = BO::Sig; b.sig = y->sig; b.sym = y; b.ty = y->ty; b.loc = loc; (void)ty; Lx* x = gElab->lowerL(&b); x->loc(nullptr, l); delete x;
}
