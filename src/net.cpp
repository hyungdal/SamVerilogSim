// 연속 대입, 게이트, UDP, 다중 드라이버 net, 강도, 지연
#include "net.h"
#include "nodes.h"
#include <set>
using namespace ast;

// ---------------------------------------------------------------- 강도: 비트마다 구간 [lo,hi] (-7..7), 음수는 0 쪽
using Iv = u8;
static inline Iv iv(int lo, int hi) { return (Iv)((lo + 7) << 4 | (hi + 7)); }
static inline int ivLo(Iv x) { return (x >> 4) - 7; }
static inline int ivHi(Iv x) { return (x & 15) - 7; }
static const Iv IV_Z = 0x77;
static V2 ivVal(Iv x) { int l = ivLo(x), h = ivHi(x); if (!l && !h) return {0, 1}; if (l > 0) return {1, 0}; if (h < 0) return {0, 0}; return {1, 1}; }
static Iv mkIv(u32 a, u32 b, int s0, int s1) { if (!b) return a ? iv(s1, s1) : iv(-s0, -s0); return a ? iv(-s0, s1) : IV_Z; }
static Iv combine(Iv a, Iv b, int mode) {   // mode: 0 보통, 1 wand, 2 wor
  static vector<u16> memo(3 * 65536, 0xffff); u16& m = memo[(size_t)mode * 65536 + a * 256 + b]; if (m != 0xffff) return (Iv)m; int lo = 9, hi = -9;
  for (int i = ivLo(a); i <= ivHi(a); i++) for (int j = ivLo(b); j <= ivHi(b); j++) { int x = std::abs(i), y = std::abs(j); int l, h; if (x > y) l = h = i; else if (y > x) l = h = j; else if (i == j) l = h = i; else if (mode == 1) l = h = -x; else if (mode == 2) l = h = x; else { l = -x; h = x; } lo = std::min(lo, l); hi = std::max(hi, h); }
  m = iv(lo, hi); return (Iv)m;
}
static Iv reduceIv(Iv x, bool resistive) { static const int R[8] = {0, 1, 1, 2, 2, 3, 5, 5}, N[8] = {0, 1, 2, 3, 4, 5, 6, 6}; auto f = [&](int s) { int a = resistive ? R[std::abs(s)] : N[std::abs(s)]; return s < 0 ? -a : a; }; return iv(f(ivLo(x)), f(ivHi(x))); }
static Iv loose(Iv x) { return iv(std::min(0, ivLo(x)), std::max(0, ivHi(x))); }
u8 strengthOf(T t, bool one) { switch (t) { case T::kw_supply0: case T::kw_supply1: return 7; case T::kw_strong0: case T::kw_strong1: return 6; case T::kw_pull0: case T::kw_pull1: return 5; case T::kw_large: return 4; case T::kw_weak0: case T::kw_weak1: return 3; case T::kw_medium: return 2; case T::kw_small: return 1; case T::kw_highz0: case T::kw_highz1: return 0; default: (void)one; return 6; } }

// ---------------------------------------------------------------- 해석기
static u64 delayOf(DelaySpec* s, V2 o, V2 n);
struct TranEv : Runnable { TranLink* t; u64 id; void run() override { TranLink* l = t; bool ok = l->pend >= 0 && l->pendId == id; delete this; if (!ok) return; l->on = l->pend; l->pend = -1; l->a->update(); l->b->update(); } };
int TranLink::want() { V2 v = ctl->ev(nullptr); return v.b ? 2 : (v.a != 0) != inv; }
void TranLink::run() {
  queued = false; if (!dly) { a->update(); b->update(); return; } int s = want(); if (pend >= 0) { if (pend == s) return; pend = -1; pendId++; } if (s == on) return;
  u64 d = delayOf(dly, {0, 0}, s == 2 ? V2{1, 1} : V2{(u64)s, 0}); if (!d) { on = s; a->update(); b->update(); return; } if (sim.now + d < sim.now) return; pend = s; auto* e = new TranEv; e->t = this; e->id = ++pendId; sim.later(e, d);
}
static int wiredMode(T k) { return k == T::kw_wand || k == T::kw_triand ? 1 : k == T::kw_wor || k == T::kw_trior ? 2 : 0; }
static std::unordered_map<Resolver*, vector<vector<Iv>>> drvIv;   // 구간으로 직접 주어진 드라이버 값
static void ownIv(Resolver* r, vector<Iv>& o) {
  o.assign(r->w, IV_Z); int mode = wiredMode(r->kind); auto& di = drvIv[r]; if (di.size() < r->d.size()) di.resize(r->d.size());
  for (size_t k = 0; k < r->d.size(); k++) { Driver* d = r->d[k]; const Value& v = r->val[k]; for (u32 i = 0; i < d->w; i++) { u32 p = (u32)d->lsb + i; Iv x; if (!di[k].empty()) x = di[k][i]; else { V2 b = wv::bit(v.words(), v.w, i); x = mkIv((u32)b.a, (u32)b.b, d->s0, d->s1); } o[p] = combine(o[p], x, mode); } }
  Iv p = r->kind == T::kw_tri0 ? iv(-5, -5) : r->kind == T::kw_tri1 ? iv(5, 5) : r->kind == T::kw_supply0 ? iv(-7, -7) : r->kind == T::kw_supply1 ? iv(7, 7) : IV_Z; if (p != IV_Z) for (auto& x : o) x = combine(x, p, 0);
}
static void storeRes(Resolver* r, const vector<Iv>& o) {
  vector<Iv> old; if (!r->sdep.empty()) old = r->str; r->str = o; u64* t = WTMP(r->w); wv::zero(t, r->w); for (u32 i = 0; i < r->w; i++) { V2 b = ivVal(o[i]); if (r->kind == T::kw_trireg && o[i] == IV_Z) { b = wv::bit(r->hold.words(), r->w, i); r->str[i] = mkIv((u32)b.a, (u32)b.b, 2, 2); } if (b.a | b.b) wv::setBit(t, r->w, i, (u32)b.a, (u32)b.b); }
  if (r->kind == T::kw_trireg) r->hold = Value::mkWide(r->w, t); Loc l; l.sig = r->sig; l.leaf = r->leaf; l.v = r->v; l.w = r->w; storeInt(l, t, r->w);
  if (!r->sdep.empty() && old != r->str) for (CaNode* c : r->sdep) c->fire();
}
void Resolver::compute(u64* o, vector<u8>*, bool) {   // 모두 strong인 경우
  u32 n = nW(w); wv::allZ(o, w); u64* t = WTMP(w); int mode = wiredMode(kind);
  for (size_t k = 0; k < d.size(); k++) { const u64* s = val[k].words(); if (d[k]->w != w) { wv::allZ(t, w); wv::insert(t, w, s, d[k]->w, d[k]->lsb); s = t; }
    for (u32 i = 0; i < n; i++) { u64 a = o[i], b = o[n + i], c = s[i], e = s[n + i], za = ~a & b, zc = ~c & e, ra, rb; if (mode == 1) { u64 o0 = (~a & ~b) | (~c & ~e); u64 x = (a & b) | (c & e); rb = x & ~o0; ra = (a | c) & ~o0; ra |= rb; rb &= ~(za & zc); } else if (mode == 2) { u64 o1 = (a & ~b) | (c & ~e); u64 x = (a & b) | (c & e); rb = x & ~o1; ra = o1 | rb; } else { u64 df = (a ^ c) | (b ^ e); ra = a | c | df; rb = b | e | df; } u64 z1 = za, z2 = zc & ~za, m = i == n - 1 ? topMask(w) : ~0ull; o[i] = ((z1 & c) | (z2 & a) | (~z1 & ~z2 & ra)) & m; o[n + i] = ((z1 & e) | (z2 & b) | (~z1 & ~z2 & rb)) & m; } }
  if (kind == T::kw_tri0 || kind == T::kw_tri1) for (u32 i = 0; i < n; i++) { u64 z = ~o[i] & o[n + i]; o[n + i] &= ~z; if (kind == T::kw_tri1) o[i] |= z; }
}
void Resolver::update() {
  if (plain && trans.empty()) { u64* t = WTMP(w); compute(t, nullptr); Loc l; l.sig = sig; l.leaf = leaf; l.v = v; l.w = w; storeInt(l, t, w); return; }
  if (trans.empty()) { vector<Iv> o; ownIv(this, o); storeRes(this, o); return; }
  vector<Resolver*> comp{this}; std::unordered_map<Resolver*, size_t> ix{{this, 0}}; vector<TranLink*> links; std::unordered_set<TranLink*> seen;
  for (size_t i = 0; i < comp.size(); i++) for (auto* t : comp[i]->trans) { if (!seen.insert(t).second) continue; links.push_back(t); for (Resolver* r : {t->a, t->b}) if (ix.emplace(r, comp.size()).second) comp.push_back(r); }
  vector<vector<Iv>> own(comp.size()), cur; for (size_t i = 0; i < comp.size(); i++) ownIv(comp[i], own[i]); cur = own; vector<int> st; for (auto* t : links) st.push_back(t->state());
  vector<vector<char>> fx(comp.size()); for (size_t i = 0; i < comp.size(); i++) if (Signal* s = comp[i]->sig; s->force) { fx[i].assign(comp[i]->w, 0); V2 u; for (u32 k = 0; k < comp[i]->w; k++) if (isForced(s, comp[i]->leaf, k, u)) { V2 b = wv::bit(comp[i]->v->words(), comp[i]->w, k); own[i][k] = mkIv((u32)b.a, (u32)b.b, 6, 6); fx[i][k] = 1; } } cur = own;   // force한 비트는 그 값을 내는 strong 드라이버로 본다
  for (int it = 0; it < 200; it++) { auto nx = own; for (size_t k = 0; k < links.size(); k++) { auto* t = links[k]; if (!st[k]) continue; size_t a = ix[t->a], b = ix[t->b]; for (u32 i = 0; i < t->w; i++) { Iv x = cur[a][t->al + i], y = cur[b][t->bl + i]; bool f0 = !fx[a].empty() && fx[a][t->al + i], f1 = !fx[b].empty() && fx[b][t->bl + i]; if (!t->port) { x = reduceIv(x, t->res); y = reduceIv(y, t->res); } else { if (f0 && x != IV_Z) x = iv(ivLo(x) < 0 ? -7 : 7, ivHi(x) > 0 ? 7 : -7); if (f1 && y != IV_Z) y = iv(ivLo(y) < 0 ? -7 : 7, ivHi(y) > 0 ? 7 : -7); } if (st[k] == 2) { x = loose(x); y = loose(y); } Iv &p = nx[a][t->al + i], &q = nx[b][t->bl + i]; if (!f0) p = combine(p, y, wiredMode(t->a->kind)); if (!f1) q = combine(q, x, wiredMode(t->b->kind)); } } if (nx == cur) break; cur = nx; }
  for (size_t i = 0; i < comp.size(); i++) storeRes(comp[i], cur[i]);
}
void netUpdate(Driver* d, const u64* v) { Value& x = d->res->val[d->idx]; if (wv::same(x.words(), v, d->w)) return; wv::copy(x.words(), v, d->w); d->res->update(); }
static void netUpdateIv(Driver* d, Iv x) { auto& v = drvIv[d->res]; if (v.size() < d->res->d.size()) v.resize(d->res->d.size()); auto& q = v[d->idx]; if (q.size() == 1 && q[0] == x) return; q.assign(1, x); d->res->update(); }
void countDrivers(Signal* s, u32 leaf, u32 bit, u32 cnt[3]) {   // $countdrivers: 0, 1, x를 내는 드라이버 수. tran 게이트는 건너편 net의 값을 내는 드라이버 하나로 센다
  auto add = [&](V2 b) { if (b.b) { if (b.a) cnt[2]++; } else cnt[b.a ? 1 : 0]++; };
  Resolver* r0 = s->net && leaf < s->net->size() ? (*s->net)[leaf].res : nullptr;
  if (!r0) { Value* v = leafValue(s, leaf); if (v->k != VK::Int || bit >= v->w) return; V2 b = wv::bit(v->words(), v->w, bit); isForced(s, leaf, bit, b); add(b); return; }
  vector<std::pair<Resolver*, u32>> q{{r0, bit}}; std::set<std::pair<Resolver*, u32>> seen{q[0]};
  for (size_t i = 0; i < q.size(); i++) { auto [r, n] = q[i]; auto& di = drvIv[r];
    for (size_t k = 0; k < r->d.size(); k++) { Driver* d = r->d[k]; if ((i64)n < d->lsb || (i64)n >= d->lsb + (i64)d->w) continue; u32 p = (u32)(n - d->lsb); add(k < di.size() && !di[k].empty() ? ivVal(di[k][p]) : wv::bit(r->val[k].words(), r->val[k].w, p)); }
    for (auto* t : r->trans) { if (!t->state()) continue; auto go = [&](Resolver* a, u32 al, Resolver* b, u32 bl) { if (r != a || n < al || n >= al + t->w) return; u32 m = n - al + bl; if (!t->port) add(wv::bit(b->v->words(), b->v->w, m)); else if (seen.insert({b, m}).second) q.push_back({b, m}); }; go(t->a, t->al, t->b, t->bl); go(t->b, t->bl, t->a, t->al); } }
}
static Iv strengthAt(Signal* s, u32 leaf, u32 bit) {
  Value* v = leafValue(s, leaf); if (v->k != VK::Int || bit >= v->w) return IV_Z; V2 b = wv::bit(v->words(), v->w, bit); if (s->force || !(s->flags & SF_NET) || !s->net || leaf >= s->net->size()) return mkIv((u32)b.a, (u32)b.b, 6, 6);
  NetLeaf& L = (*s->net)[leaf]; if (L.res && !L.res->plain && bit < L.res->str.size()) return L.res->str[bit]; int s0 = 0, s1 = 0; bool anyd = false; for (Driver* d : L.drv) if (bit >= d->lsb && bit < d->lsb + d->w) { if (L.res && L.res->plain) { V2 q = wv::bit(L.res->val[d->idx].words(), d->w, bit - (u32)d->lsb); if (q.b && !q.a) continue; } anyd = true; s0 = std::max<int>(s0, d->s0); s1 = std::max<int>(s1, d->s1); }
  if (!anyd) { if (s->netKind == T::kw_tri0 || s->netKind == T::kw_tri1) return mkIv((u32)b.a, (u32)b.b, 5, 5); return mkIv((u32)b.a, (u32)b.b, 6, 6); } return mkIv((u32)b.a, (u32)b.b, s0, s1);
}
string strengthStr(Signal* s, u32 leaf, u32 bit) {
  static const char* N[8] = {"Hi", "Sm", "Me", "We", "La", "Pu", "St", "Su"}; Iv x = strengthAt(s, leaf, bit); int l = ivLo(x), h = ivHi(x); if (!l && !h) return "HiZ"; if (l == h) return string(N[std::abs(l)]) + (l > 0 ? "1" : "0"); if (l == -h) return string(N[h]) + "X"; if (!l) return string(N[h]) + "H"; if (!h) return string(N[-l]) + "L"; if (l < 0 && h > 0) return std::to_string(-l) + std::to_string(h) + "X"; if (l > 0) return std::to_string(h) + std::to_string(l) + "1"; return std::to_string(-l) + std::to_string(-h) + "0";
}

// ---------------------------------------------------------------- 연속 대입 노드
struct CaEv : Runnable { CaNode* c; u64 id; void run() override; };
static vector<CaEv*> caPool;
void CaEv::run() { CaNode* n = c; u64 i = id; caPool.push_back(this); if (!n->havePend || n->pendId != i) return; n->havePend = false; n->last = std::move(n->pend); n->drive(n->last.words()); }
V2 ivLogic(u8 x) { return ivVal(x); }
void caPut(CaTarget& x, const u64* v, bool iv) {   // 대상 하나에 값을 넣는다
  bool r = x.drv && x.drv->res; if (iv) { if (r) netUpdateIv(x.drv, (Iv)v[0]); else storeV2(x.l, ivVal((Iv)v[0]), 1); return; } if (r) netUpdate(x.drv, v); else storeInt(x.l, v, x.w);
}
void CaNode::drive(const u64* v) {
  auto put = [&](CaTarget& x, const u64* q) { if (x.mp) mpRecv(x.mp, q); else caPut(x, q, isIv); };
  if (isIv || (t.size() == 1 && t[0].w == w)) { put(t[0], v); return; }
  for (auto& x : t) { u64* q = WTMP(x.w); wv::extract(q, x.w, v, w, x.off); if (x.two) toTwo(q, x.w); put(x, q); }
}
static u64 delayOf(DelaySpec* s, V2 o, V2 n) {   // 한 비트 전이의 지연
  auto get = [&](int i) { Value v; s->d[i]->evv(nullptr, v); return scaleDelay(v, s->sg[i], s->sc); }; u64 r; if (s->n == 1) r = get(0); else { int k = n.b ? (n.a ? 3 : 2) : n.a ? 0 : 1; (void)o; if (k < 2) r = get(k); else if (k == 2) r = s->n == 3 ? get(2) : std::min(get(0), get(1)); else { r = std::min(get(0), get(1)); if (s->n == 3) r = std::min(r, get(2)); } }
  return r;
}
void CaNode::delayed(const Value& nv) {
  if (havePend) { if (wv::same(nv.words(), pend.words(), nv.w)) return; havePend = false; pendId++; }
  if (last.k == VK::Int && !never && wv::same(nv.words(), last.words(), nv.w)) return; u64 d = 0; DelaySpec* s = dly;
  while (s) { u64 m = 0; if (s->n == 1) m = delayOf(s, {0, 0}, {0, 0}); else if (isIv) m = delayOf(s, ivVal((Iv)last.a), ivVal((Iv)nv.a)); else { bool any = false; for (u32 i = 0; i < nv.w; i++) { V2 o = wv::bit(last.words(), last.w, i), n = wv::bit(nv.words(), nv.w, i); if (o.a == n.a && o.b == n.b) continue; any = true; m = std::max(m, delayOf(s, o, n)); } if (!any) m = delayOf(s, {1, 1}, wv::bit(nv.words(), nv.w, 0)); } d += m; s = s->add; }
  never = false; if (!d) { last = nv; drive(nv.words()); return; } pend = nv; havePend = true; pendId++; CaEv* e; if (caPool.empty()) e = new CaEv; else { e = caPool.back(); caPool.pop_back(); } e->c = this; e->id = pendId; if (sim.now + d >= sim.now) sim.later(e, d);
}
void CaNode::run() {
  queued = false; if (ic) { ic->recv(); return; } if (fast) { setSig(fast, rhs->ev(nullptr)); return; }
  if (!isInt) { Value v; rhs->evv(nullptr, v); if (dly) { Value s; dly->d[0]->evv(nullptr, s); u64 d = scaleDelay(s, dly->sg[0], dly->sc); if (d) { u64 id = ++pendId; auto* self = this; sim.at(sim.now + d)->fns.push_back([self, id, v]() mutable { if (self->pendId == id) storeVal(self->t[0].l, std::move(v)); }); return; } } storeVal(t[0].l, std::move(v)); return; }
  u64* d = WTMP(w); if (w <= 64) { V2 v = rhs->ev(nullptr); d[0] = v.a; d[1] = v.b; } else rhs->evw(nullptr, d);
  if (dly) { delayed(Value::mkWide(w, d)); return; } drive(d);
}

void CaNode::early() {   // 시각 0, 스레드가 시작하기 전
  for (auto& x : t) if (x.mp) mpInit(x.mp); if (dly && isInt) drive(last.words()); if (!late) { fire(); return; }
  if (!konst && !dly && isInt && !isIv) { Value x = Value::mkX(w); drive(x.words()); }
}
void CaNode::start() {   // 시각 0, always @(...)가 기다리기 시작한 뒤: 상수를 전파한다
  if (!late) return; late = false; if (init) { drive(last.words()); never = false; } fire();
}
// ---------------------------------------------------------------- 포트 버퍼와 interconnect 지연 (-ginterconnect, 32.4.4)
static std::unordered_map<Symbol*, IcDrv*> icPorts;
IcDrv* icPort(Symbol* y) { auto f = icPorts.find(y); return f == icPorts.end() ? nullptr : f->second; }
static void netUpdateIvN(Driver* d, const Iv* x, u32 n) { auto& v = drvIv[d->res]; if (v.size() < d->res->d.size()) v.resize(d->res->d.size()); auto& q = v[d->idx]; if (q.size() == n && std::equal(x, x + n, q.begin())) return; q.assign(x, x + n); d->res->update(); }
static int ivSt(Iv x) { V2 v = ivVal(x); return (int)(v.a & 1) | (int)(v.b & 1) << 1; }
void IcDrv::sched(u64 at) { for (u64 x : times) if (x == at) return; times.push_back(at); sim.later(this, at - sim.now); }
void IcDrv::recv() {   // 지연은 받은 값의 전이(전 값 -> 새 값)로 고른다
  u64 now = sim.now; bool ch = false;
  for (u32 i = 0; i < b.size(); i++) {
    B& q = b[i]; Iv n = strengthAt(src[i].s, src[i].leaf, src[i].bit); if (n == q.in) continue; int ol = ivSt(q.in), nl = ivSt(n); q.in = n;
    if (ol == nl) { if (q.has) q.pend = n; else if (q.out != n) { q.out = n; ch = true; } continue; }   // 강도만 바뀌면 가는 중인 값도 강도만 바꾼다
    if (q.has && q.at <= now) { q.out = q.pend; ch = true; }   // 이 시각에 도착할 값은 도착한 것으로 본다. 아직 가는 중인 값은 버린다
    q.has = false; u64 d = q.d ? q.d[EDGE[ol][nl]] : 0; if (nl == ivSt(q.out) || !d || now + d < now) { if (q.out != n) { q.out = n; ch = true; } continue; }
    q.has = true; q.pend = n; q.at = now + d; sched(q.at); }
  if (ch) put();
}
void IcDrv::run() { std::erase(times, sim.now); bool ch = false; for (B& q : b) if (q.has && q.at <= sim.now) { q.has = false; if (q.out != q.pend) { q.out = q.pend; ch = true; } } if (ch) put(); }
void IcDrv::put() {
  for (auto& x : ca->t) {
    if (!x.mp && x.drv && x.drv->res) { Iv* v = (Iv*)alloca(x.w); for (u32 i = 0; i < x.w; i++) v[i] = b[x.off + i].out; netUpdateIvN(x.drv, v, x.w); continue; }
    u64* w = WTMP(x.w); wv::zero(w, x.w); for (u32 i = 0; i < x.w; i++) { V2 q = ivVal(b[x.off + i].out); if (q.a | q.b) wv::setBit(w, x.w, i, (u32)q.a, (u32)q.b); }   // 변수이거나 경로 지연이 붙은 대상에는 값만 넣는다
    if (x.two) toTwo(w, x.w); if (x.mp) mpRecv(x.mp, w); else if (x.l.v) storeInt(x.l, w, x.w); }
}
bool Elab::icNode(PendIc& c) {   // c.r의 값을 c.l로 옮기는 버퍼를 만든다. 고정된 신호 조각으로 나눌 수 없으면 false
  vector<BX*> ss, ts; lvTargets(c.r, ss); lvTargets(c.l, ts); u32 w = c.l->ty->w, off = w; vector<IcDrv::Src> src(w);
  for (BX* x : ss) { Signal* s; u32 lf, sw; i64 ls; bool p; if (!sigRef(x, s, lf, ls, sw, p) || x->ty->w > off) return false; Loc q; lowerL(x)->loc(nullptr, q); i64 l0 = q.part ? q.lsb : 0; if (!q.sig || !q.v || q.v->k != VK::Int || l0 < 0 || l0 + x->ty->w > q.v->w) return false; off -= x->ty->w; for (u32 i = 0; i < x->ty->w; i++) src[off + i] = {q.sig, q.leaf, (u32)l0 + i}; }
  if (off) return false; auto* n = new CaNode; n->w = w; n->isIv = n->imm = true; n->last = Value::mkX(w); deps(c.r, n->deps); off = w; for (BX* x : ts) { off -= x->ty->w; driveNet(x, n, off, T::Eof, T::Eof, c.loc); } for (auto& x : n->t) if (x.drv) x.drv->isIv = true;
  auto* d = new IcDrv; d->ca = n; d->port = c.port; d->inst = c.inst; d->out = c.out; d->src = std::move(src); d->b.resize(w); n->ic = d; cas.push_back(n); icPorts[c.port] = d; return true;
}
static std::map<std::pair<Signal*, u32>, u32> ufBase; static vector<u32> ufP;   // net 비트의 묶음
static u32 ufBit(Signal* s, u32 leaf, u32 bit) { auto r = ufBase.emplace(std::make_pair(s, leaf), (u32)ufP.size()); if (r.second) { u32 w = std::max(leafValue(s, leaf)->w, bit + 1); for (u32 i = 0; i < w; i++) ufP.push_back((u32)ufP.size()); } return r.first->second + bit; }
static u32 ufFind(u32 x) { while (ufP[x] != x) x = ufP[x] = ufP[ufP[x]]; return x; }
bool icSameNet(Symbol* y, u32 sbit, IcDrv* d, u32 bit) {
  if (ufP.empty()) {   // 포트 버퍼와 양방향 포트 연결로 이어진 비트는 같은 net이다
    auto join = [](u32 a, u32 b) { a = ufFind(a); b = ufFind(b); ufP[a] = b; };
    for (auto& [p, q] : icPorts) for (auto& x : q->ca->t) if (x.drv) for (u32 i = 0; i < x.w; i++) { auto& s = q->src[x.off + i]; u32 a = ufBit(s.s, s.leaf, s.bit), e = ufBit(x.drv->sig, x.drv->leaf, (u32)x.drv->lsb + i); join(a, e); }
    for (Resolver* r : gElab->resolvers) for (TranLink* t : r->trans) if (t->port) for (u32 i = 0; i < t->w; i++) { u32 a = ufBit(t->a->sig, t->a->leaf, t->al + i), e = ufBit(t->b->sig, t->b->leaf, t->bl + i); join(a, e); } }
  Signal* s = y->sig; if (!s) return false; u32 leaf = 0; i64 lsb = sbit; while (s->alias) { leaf += s->aLeaf; if (s->aPart) lsb += s->aLsb; s = s->alias; }
  Value* v = leafValue(s, leaf); if (v->k != VK::Int || lsb < 0 || lsb >= v->w) return false; auto& q = d->src[bit]; u32 a = ufBit(s, leaf, (u32)lsb), e = ufBit(q.s, q.leaf, q.bit); if (ufFind(a) == ufFind(e)) return true;
  for (auto& x : d->ca->t) if (x.drv && bit >= x.off && bit < x.off + x.w) { e = ufBit(x.drv->sig, x.drv->leaf, (u32)x.drv->lsb + bit - x.off); if (ufFind(a) == ufFind(e)) return true; } return false;
}
vector<std::pair<IcDrv*, u32>> icFed(Symbol* y, u32 bit) {
  static std::multimap<std::tuple<Signal*, u32, u32>, std::pair<IcDrv*, u32>> fed; static size_t built = ~(size_t)0;
  if (built != icPorts.size()) { built = icPorts.size(); fed.clear(); for (auto& [p, d] : icPorts) for (u32 i = 0; i < d->src.size(); i++) fed.insert({std::make_tuple(d->src[i].s, d->src[i].leaf, d->src[i].bit), {d, i}}); }
  vector<std::pair<IcDrv*, u32>> r; Signal* s = y->sig; if (!s) return r; u32 leaf = 0; i64 lsb = bit; while (s->alias) { leaf += s->aLeaf; if (s->aPart) lsb += s->aLsb; s = s->alias; } if (lsb < 0) return r;
  auto [a, e] = fed.equal_range(std::make_tuple(s, leaf, (u32)lsb)); for (auto it = a; it != e; ++it) r.push_back(it->second); return r;
}
static bool hasUnsized(const BX* b) { if (b->isConst) return b->unsized; if (b->op != BO::Bin && b->op != BO::Un && b->op != BO::Conv) return false; for (const BX* k : b->k) if (k && hasUnsized(k)) return true; return false; }
static void caKind(const BX* b, bool& imm, bool& cst) {   // Icarus의 functor 종류를 따라 즉시 전파할 식인지, 상수가 섞였는지 본다
  if (b->isConst) { cst = true; return; }
  switch (b->op) {
    case BO::Sig: return;
    case BO::Concat: case BO::Elem: case BO::Field: break;
    case BO::Repl: caKind(b->k.back(), imm, cst); return;
    case BO::Conv: { const BX* a = b->k[0]; if (a->ty->bits() && b->ty->bits()) { if (b->ty->w < a->ty->w) { bool ar = a->op == BO::Bin && (a->t == T::Plus || a->t == T::Minus || a->t == T::Star); if (!ar || !hasUnsized(a)) imm = false; } else if (b->ty->w > a->ty->w && !a->ty->sg) cst = true; } break; }
    case BO::Un: if (b->t == T::Tilde) imm = false; else if (b->t == T::Minus) cst = true; break;
    case BO::Bin: switch (b->t) { case T::And: case T::Or: case T::Xor: case T::Xnor: case T::AndAnd: case T::OrOr: imm = false; cst = true; break; case T::Shl: case T::Shr: case T::AShl: case T::AShr: if (b->k[1]->isConst) imm = false; break; default: break; } break;
    default: imm = false; }
  for (const BX* k : b->k) if (k) caKind(k, imm, cst);
}

// ---------------------------------------------------------------- 만들기
DelaySpec* Elab::delaySpec(vector<Expr*>* d, Scope* s) {
  if (!d || d->empty()) return nullptr; auto* r = new DelaySpec; r->sc = s; for (Expr* e : *d) { BX* b = bind(e, s); if (b->ty->isReal()) b = conv(b, tyReal, e->loc); else if (!b->ty->bits()) { err(e->loc, "delay must be a number"); throw CompileError{}; } if (r->n < 3) { r->sg[r->n] = b->ty->sg; r->d[r->n++] = lower(b); } } return r;
}
bool Elab::regDriven(BX* b, SrcLoc l) {   // Verilog-2005까지는 변수를 연속으로 구동할 수 없다
  vector<BX*> t; lvTargets(b, t); for (BX* q : t) { while (!q->k.empty()) q = q->k[0]; if (q->op == BO::Sig && q->sym && q->sym->k == Symbol::Var) { err(l, "variable '%s' cannot be driven by a gate, a port or a continuous assignment before SystemVerilog", q->sym->name->c_str()); return true; } } return false;
}
void Elab::driveNet(BX* b, CaNode* ca, u32 off, T s0, T s1, SrcLoc loc) {
  if (opt.gen <= 2005 && regDriven(b, loc)) throw CompileError{};
  { BX* q = b; while (!q->k.empty()) q = q->k[0]; if (q->op == BO::Sig && q->sym) { if (q->sym->isConst && q->sym->k == Symbol::Var) { err(loc, "'%s' is a constant and cannot be driven", q->sym->name->c_str()); throw CompileError{}; } if (q->flag2) { err(loc, "'%s' is an input of the modport and cannot be driven", q->sym->name->c_str()); throw CompileError{}; } if (b->ty->isReal() && q == b && (q->sig->flags & SF_NET)) { auto x = realDrv.emplace(q->sig, loc); if (!x.second) { err(loc, "real net '%s' has more than one driver (%s)", q->sym->name->c_str(), locStr(x.first->second).c_str()); throw CompileError{}; } } } }
  Signal* s; u32 lf, w; i64 ls; bool p; CaTarget c{}; c.off = off; c.w = b->ty->w; c.two = b->ty->bits() && !b->ty->four; bool ref = sigRef(b, s, lf, ls, w, p);
  if (!ref) { for (BX* q = b; !q->k.empty(); q = q->k[0]) if (q->op == BO::Field && q->k[0]->ty->isUnion) { err(loc, "a continuous assignment to a member of an unpacked union is not supported"); throw CompileError{}; }
    BX* r = b; bool cst = true; while (!r->k.empty() && r->op != BO::Prop && r->op != BO::VifSig) { for (size_t i = 1; i < r->k.size(); i++) if (!r->k[i]->isConst) cst = false; r = r->k[0]; } if (r->op == BO::Sig && !cst) { err(loc, "the target of a continuous assignment must use constant selects"); throw CompileError{}; } if (r->op != BO::Sig) { err(loc, "invalid target of a continuous assignment"); throw CompileError{}; } if (b->op == BO::Elem) { c.l.v = nullptr; ca->t.push_back(c); return; } }
  Lx* lx = lowerL(b); lx->loc(nullptr, c.l); if (!c.l.v) { ca->t.push_back(c); return; } Signal* r = c.l.sig; if (r->flags & SF_CONST) { err(loc, "a constant cannot be driven"); throw CompileError{}; }
  if (b->ty->k == Type::Str || b->ty->handle() || b->ty->aggr() || b->ty->isReal()) { if (!(r->flags & SF_NET)) r->contDriven = true; ca->t.push_back(c); return; }
  if (!r->net) { r->net = new vector<NetLeaf>; caSigs.push_back(r); } if (r->net->size() <= c.l.leaf) r->net->resize(c.l.leaf + 1); u32 vw = c.l.v->w; i64 lsb = c.l.part ? c.l.lsb : 0; if (lsb < 0 || lsb + c.w > vw) { ca->t.push_back(c); return; }
  auto* d = new Driver{}; d->sig = r; d->leaf = c.l.leaf; d->lsb = lsb; d->w = c.w; d->ca = ca; d->s0 = strengthOf(s0, false); d->s1 = strengthOf(s1, true); d->loc = loc; (*r->net)[c.l.leaf].drv.push_back(d); c.drv = d; if (!(r->flags & SF_NET)) r->contDriven = true; ca->t.push_back(c);
}
void Elab::noteW(std::unordered_map<Signal*, vector<WRec>>& m, BX* t, SrcLoc l) {   // 변수에 쓰는 범위(가장 긴 정적 접두부)를 적어 둔다 (6.5)
  if (opt.gen <= 2005) return; vector<BX*> v; lvTargets(t, v); for (BX* b : v) { Signal* s = nullptr; u32 lf = 0, w = 0; i64 ls = 0; bool p = false; while (!sigRef(b, s, lf, ls, w, p)) { if (b->k.empty() || b->op == BO::Prop || b->op == BO::VifSig || b->op == BO::Call) { s = nullptr; break; } b = b->k[0]; } if (!s || (s->flags & SF_NET)) continue;
    u32 n = b->ty->aggr() ? (b->ty->k == Type::Fixed || b->ty->k == Type::Struct ? b->ty->leaves : 1) : 1; auto& q = m[s]; WRec r{lf, lf + n - 1, p ? ls : 0, p ? ls + (i64)w - 1 : INT64_MAX, l}; if (q.empty() || q.back().l0 != r.l0 || q.back().l1 != r.l1 || q.back().lo != r.lo || q.back().hi != r.hi || q.back().loc.seq != l.seq) q.push_back(r); }
}
void Elab::checkMixed() {
  for (auto& [s, cs] : contW) { if (!s->sym || s->sym->k != Symbol::Var) continue; auto hit = [](const WRec& a, const WRec& b) { return a.l0 <= b.l1 && b.l0 <= a.l1 && a.lo <= b.hi && b.lo <= a.hi; }; auto p = procW.find(s); bool bad = false;
    if (p != procW.end()) for (auto& c : cs) for (auto& q : p->second) if (!bad && hit(c, q)) { err(q.loc, "variable '%s' is also driven by a continuous assignment or an output port (%s)", s->sym->name->c_str(), locStr(c.loc).c_str()); bad = true; }
    for (size_t i = 0; i < cs.size() && !bad; i++) for (size_t j = 0; j < i && !bad; j++) if (cs[i].loc.seq != cs[j].loc.seq && hit(cs[i], cs[j])) { err(cs[i].loc, "variable '%s' has more than one continuous driver (%s)", s->sym->name->c_str(), locStr(cs[j].loc).c_str()); bad = true; } }
}
static bool usesVif(const BX* b) { if (b->op == BO::VifSig) return true; if (b->op == BO::Call) return false; for (const BX* k : b->k) if (k && usesVif(k)) return true; return false; }
void Elab::contAssign(Scope* s, BX* l, BX* r, vector<Expr*>* delay, T s0, T s1, SrcLoc loc) {
  if (usesVif(l) || usesVif(r)) { err(loc, "a virtual interface cannot be used in a continuous assignment"); throw CompileError{}; } noteW(contW, l, loc);   // 25.9
  if (s1 != T::Eof && (s1 == T::kw_supply0 || s1 == T::kw_strong0 || s1 == T::kw_pull0 || s1 == T::kw_weak0 || s1 == T::kw_highz0)) std::swap(s0, s1);
  if (l->op == BO::Stream) { if (l->flag) { err(loc, "invalid target of a continuous assignment"); throw CompileError{}; } BX* v = r; if (!v->ty->bits()) v = conv(v, tyBits(l->ty->w, false, true), loc, true); else if (v->ty->w > l->ty->w) v = partSel(v, v->ty->w - l->ty->w, l->ty->w, loc); BX* q = mk(BO::Stream, l->ty, loc, {v}); q->t = l->t; q->n = l->n; r = q; l = mk(BO::Concat, l->ty, loc, l->k); }
  bool whole = l->op != BO::Agg && l->op != BO::Slice && (l->ty->k == Type::Fixed || l->ty->k == Type::Struct) && (s0 != T::Eof || s1 != T::Eof);   // 세기는 원소마다 준다
  if (l->op == BO::Agg || l->op == BO::Slice || whole) { u32 n = whole ? (l->ty->k == Type::Struct ? (u32)l->ty->f.size() : l->ty->count()) : l->op == BO::Agg ? (u32)l->k.size() : l->sw; for (u32 i = 0; i < n; i++) { BX *a, *v; if (l->ty->k == Type::Struct) { if (whole) { a = mk(BO::Field, l->ty->f[i].ty, loc, {l}); a->n = i; } else a = l->k[i]; v = mk(BO::Field, l->ty->f[i].ty, loc, {r}); v->n = i; } else { v = sel(r, mkConst(Value::mkInt(32, (u64)(l->ty->l <= l->ty->r ? l->ty->l + i : l->ty->l - (i64)i)), tyInt, loc), loc); if (whole) a = sel(l, v->k[1], loc); else if (l->op == BO::Agg) a = l->k[i]; else { Type* bt = l->k[0]->ty; i64 p = l->n + i; a = sel(l->k[0], mkConst(Value::mkInt(32, (u64)(bt->l <= bt->r ? bt->l + p : bt->l - p)), tyInt, loc), loc); } } contAssign(s, a, assignConv(v, a->ty, loc), delay, s0, s1, loc); } return; }
  vector<Dep> dp; deps(r, dp); bool dyn = false; for (auto& d : dp) if (!d.sig) dyn = true;
  if (dyn) {   // 핸들을 거치는 식은 프로세스로 처리한다
    Code* c = new Code; c->scope = s; c->name = "assign"; c->fi = new FrameInfo; CodeGen g{}; g.c = c; g.sc = s; g.fi = c->fi; FrameInfo* sf = curFi; curFi = c->fi; vector<BX*> t; lvTargets(l, t); for (BX* b : t) { Signal* q; u32 a1, a2; i64 a3; bool a4; if (sigRef(b, q, a1, a3, a2, a4)) q->contDriven = true; } BX* lv = l; assignBX(g, lv, r, loc); EvCtl* e = levelCtl({r}, loc); emit(g, Op::WaitEv, loc).p = e; emit(g, Op::Jmp, loc).t = 0; curFi = sf; procs.push_back({c, s, T::kw_assign, loc}); return; }
  auto* n = new CaNode; n->rhs = lower(r); n->w = l->ty->w; n->isInt = l->ty->bits(); n->dly = delaySpec(delay, s); n->deps = dp; vector<BX*> t; lvTargets(l, t); u32 off = l->ty->w;
  if (!n->isInt) driveNet(l->op == BO::Conv ? l->k[0] : l, n, 0, s0, s1, loc); else for (BX* b : t) { if (b->op == BO::StrIdx || b->op == BO::Slice) { err(loc, "invalid target of a continuous assignment"); throw CompileError{}; } off -= b->ty->w; BX* q = b; while (!q->k.empty()) q = q->k[0]; VarDecl* v = q->sym && q->sym->k == Symbol::Net ? q->sym->vd : nullptr; if (v && v->netDelay && !v->init) { DelaySpec* nd = delaySpec(v->netDelay, q->sym->sc); if (!n->dly) n->dly = nd; else n->dly->add = nd; } driveNet(b, n, off, s0, s1, loc); }
  if (n->isInt) n->last = Value::mkX(n->w); n->imm = true; caKind(r, n->imm, n->late); n->konst = r->isConst; if (n->dly) n->imm = false; cas.push_back(n);
}

// ---------------------------------------------------------------- 게이트
struct StrSrc { Signal* s = nullptr; u32 leaf = 0, bit = 0; };
struct SwEx : Ex {   // 스위치와 3상태 게이트: 결과는 강도 구간 하나(8비트)
  T k; Ex *d, *c, *c2 = nullptr; int s0, s1; StrSrc src; SwEx(T t, Ex* x, Ex* y, int a, int b) : k(t), d(x), c(y), s0(a), s1(b) { w = 8; }
  Iv data(Frame* f, bool neg) { V2 v = d->ev(f); if (v.b) v = {1, 1}; else if (neg) v.a ^= 1; return mkIv((u32)v.a, (u32)v.b, s0, s1); }
  Iv chan(Frame* f, bool res) { if (src.s) return reduceIv(strengthAt(src.s, src.leaf, src.bit), res); V2 v = d->ev(f); return reduceIv(mkIv((u32)v.a, (u32)v.b, 6, 6), res); }
  V2 ev(Frame* f) override {
    V2 g = c->ev(f); auto gate = [&](Iv x, bool on1, V2 q) -> Iv { if (q.b) return loose(x); return (q.a != 0) == on1 ? x : IV_Z; }; Iv r;
    switch (k) { case T::kw_bufif0: r = gate(data(f, false), false, g); break; case T::kw_bufif1: r = gate(data(f, false), true, g); break; case T::kw_notif0: r = gate(data(f, true), false, g); break; case T::kw_notif1: r = gate(data(f, true), true, g); break;
      case T::kw_nmos: r = gate(chan(f, false), true, g); break; case T::kw_rnmos: r = gate(chan(f, true), true, g); break; case T::kw_pmos: r = gate(chan(f, false), false, g); break; case T::kw_rpmos: r = gate(chan(f, true), false, g); break;
      default: { Iv x = chan(f, k == T::kw_rcmos); V2 h = c2->ev(f); if ((g.a && !g.b) || (!h.a && !h.b)) r = x; else if (!g.b && !h.b) r = IV_Z; else r = loose(x); } }
    return {r, 0}; }
};
static int instCount(Elab* E, const InstDecl& d, Scope* s) { if (d.dims.empty()) return 0; int n = 1; for (auto& x : d.dims) { i64 l = E->constInt(x.l, s), r = x.k == Dim::Range && x.r ? E->constInt(x.r, s) : 0; n *= (int)(x.r ? (l > r ? l - r : r - l) + 1 : l); } return n; }
static BX* term(Elab* E, BX* b, int i, int n, SrcLoc l) {   // 배열 인스턴스 i가 받는 비트
  if (b->ty->isReal()) b = E->conv(b, tyBits(64, true, true), l); if (!b->ty->bits()) { E->err(l, "gate terminals must be scalar expressions"); throw CompileError{}; }
  if (n && b->ty->w == (u32)n) return n == 1 ? b : E->partSel(b, n - 1 - i, 1, l); if (b->ty->w == 1) return b; if (n && b->ty->w != 1) { E->err(l, "terminal width %u does not match the %d gate instances", b->ty->w, n); throw CompileError{}; } return E->partSel(b, 0, 1, l);
}
void Elab::gate(Scope* s, Item* it) {
  T k = it->kw; DelaySpec* dly = nullptr; T s0 = it->str0, s1 = it->str1; auto isOne = [](T t) { return t == T::kw_supply1 || t == T::kw_strong1 || t == T::kw_pull1 || t == T::kw_weak1 || t == T::kw_highz1; }; if (s0 != T::Eof && isOne(s0)) std::swap(s0, s1); if (s1 != T::Eof && !isOne(s1)) std::swap(s0, s1);
  for (auto& d : it->insts) {
    int n = instCount(this, d, s); size_t na = d.conns.size(); vector<BX*> a; for (auto& c : d.conns) { if (!c.e) { a.push_back(nullptr); continue; } implicitNets(c.e, s); a.push_back(bind(c.e, s)); if (a.back()->op == BO::Stream) { err(c.e->loc, "a streaming concatenation cannot be a gate terminal"); throw CompileError{}; } }
    auto need_ = [&](size_t lo, size_t hi) { if (na < lo || na > hi) { err(d.loc, "wrong number of terminals for %s gate (%zu)", tokName(k), na); throw CompileError{}; } };
    for (int i = 0; i < std::max(1, n); i++) {
      auto in = [&](size_t q) -> BX* { if (!a[q]) return mkConst(Value::mkZ(1), tyLogic, d.loc); return term(this, a[q], i, n, d.loc); }; auto out = [&](size_t q) -> BX* { return a[q] ? term(this, a[q], i, n, d.loc) : nullptr; };
      dly = delaySpec(it->delay, s);
      auto add = [&](BX* o, Ex* e, bool isIv, vector<Dep> dp, T x0, T x1) { if (!o) return; if (!isLv(o)) { err(d.loc, "gate output must be a net"); throw CompileError{}; } auto* c = new CaNode; c->rhs = e; c->konst = dp.empty(); c->late = c->konst || k == T::kw_and || k == T::kw_nand || k == T::kw_or || k == T::kw_nor || k == T::kw_xor || k == T::kw_xnor; c->imm = !dly && (k == T::kw_pullup || k == T::kw_pulldown); c->isIv = isIv; c->w = isIv ? 8 : 1; c->dly = dly; c->deps = std::move(dp); c->last = isIv ? Value::mkInt(8, iv(-6, 6)) : Value::mkX(1); driveNet(o, c, 0, x0, x1, d.loc); if (c->t[0].drv) { c->t[0].drv->isIv = isIv; if (!(c->t[0].l.sig->flags & SF_NET) && o->op != BO::Sig && false) {} } cas.push_back(c); };
      switch (k) {
        case T::kw_and: case T::kw_nand: case T::kw_or: case T::kw_nor: case T::kw_xor: case T::kw_xnor: { need_(2, 100000); T op = k == T::kw_and || k == T::kw_nand ? T::And : k == T::kw_or || k == T::kw_nor ? T::Or : T::Xor; BX* e = binop(op, in(1), mkConst(Value::mkInt(1, op == T::And), tyLogic, d.loc), d.loc); for (size_t q = 2; q < na; q++) e = binop(op, e, in(q), d.loc); if (k == T::kw_nand || k == T::kw_nor || k == T::kw_xnor) { BX* u = mk(BO::Un, tyLogic, d.loc, {e}); u->t = T::Tilde; e = fold(u); } vector<Dep> dp; deps(e, dp); add(out(0), lower(e), false, dp, s0, s1); break; }
        case T::kw_buf: case T::kw_not: { need_(2, 100000); BX* x = in(na - 1); BX* e; if (k == T::kw_buf) e = binop(T::Xor, x, mkConst(Value::mkInt(1, 0), tyLogic, d.loc), d.loc); else { BX* u = mk(BO::Un, tyLogic, d.loc, {x}); u->t = T::Tilde; e = fold(u); } for (size_t q = 0; q + 1 < na; q++) { vector<Dep> dp; deps(e, dp); add(out(q), lower(e), false, dp, s0, s1); } break; }
        case T::kw_pullup: case T::kw_pulldown: { need_(1, 100000); bool up = k == T::kw_pullup; T x = it->str0 != T::Eof ? it->str0 : it->str1, y = it->str1 != T::Eof ? it->str1 : it->str0; T st = up ? (isOne(x) ? x : isOne(y) ? y : T::kw_pull1) : (x != T::Eof && !isOne(x) ? x : y != T::Eof && !isOne(y) ? y : T::kw_pull0); for (size_t q = 0; q < na; q++) { auto* c = new ConstEx({up, 0}); c->w = 1; add(out(q), c, false, {}, up ? T::kw_pull0 : st, up ? st : T::kw_pull1); } break; }
        case T::kw_tran: case T::kw_rtran: need_(2, 2); tran(s, out(0), out(1), nullptr, k, d.loc); break;
        case T::kw_tranif0: case T::kw_tranif1: case T::kw_rtranif0: case T::kw_rtranif1: need_(3, 3); tran(s, out(0), out(1), in(2), k, d.loc); if (dly && !trans.empty() && trans.back()->ctl) trans.back()->dly = dly; break;
        default: {
          bool cm = k == T::kw_cmos || k == T::kw_rcmos; need_(cm ? 4 : 3, cm ? 4 : 3); BX *x = in(1), *c = in(2); auto* e = new SwEx(k, lower(x), lower(c), strengthOf(s0, false), strengthOf(s1, true)); vector<Dep> dp; deps(x, dp); deps(c, dp); if (cm) { BX* c2 = in(3); e->c2 = lower(c2); deps(c2, dp); }
          Signal* g; u32 lf, w; i64 ls; bool p; if (k != T::kw_bufif0 && k != T::kw_bufif1 && k != T::kw_notif0 && k != T::kw_notif1 && sigRef(x, g, lf, ls, w, p)) { Lx* lx = lowerL(x->op == BO::Conv ? x->k[0] : x); Loc l; lx->loc(nullptr, l); if (l.v) e->src = {l.sig, l.leaf, l.part ? (u32)l.lsb : 0}; }
          add(out(0), e, true, dp, s0, s1); } } } }
}
void Elab::tran(Scope*, BX* a, BX* b, BX* ctl, T k, SrcLoc l, bool port) {
  auto res = [&](BX* x, u32& lsb) -> Resolver* {
    Signal* s; u32 lf, w; i64 ls; bool p; if (!x || !sigRef(x, s, lf, ls, w, p) || !x->ty->bits()) { err(l, "bidirectional connection needs a net"); throw CompileError{}; } Loc q; lowerL(x)->loc(nullptr, q); Signal* r = q.sig; if (!(r->flags & SF_NET)) { err(l, "bidirectional connection needs a net"); throw CompileError{}; }
    if (!r->net) { r->net = new vector<NetLeaf>; caSigs.push_back(r); } if (r->net->size() <= q.leaf) r->net->resize(q.leaf + 1); NetLeaf& L = (*r->net)[q.leaf]; if (!L.res) { L.res = new Resolver; L.res->sig = r; L.res->leaf = q.leaf; L.res->v = q.v; L.res->w = q.v->w; L.res->plain = false; } lsb = q.part ? (u32)q.lsb : 0; return L.res; };
  u32 al, bl; Resolver *x = res(a, al), *y = res(b, bl); u32 w = std::min(a->ty->w, b->ty->w); if (x == y && al == bl) return; auto* t = new TranLink; t->port = port; t->a = x; t->b = y; t->al = al; t->bl = bl; t->w = w; t->inv = k == T::kw_tranif0 || k == T::kw_rtranif0; t->res = k == T::kw_rtran || k == T::kw_rtranif0 || k == T::kw_rtranif1; if (ctl) { t->ctl = lower(ctl); vector<Dep> d; deps(ctl, d); for (auto& q : d) if (q.sig) addDep(q, t); trans.push_back(t); } x->trans.push_back(t); if (x != y) y->trans.push_back(t);
}

// ---------------------------------------------------------------- UDP
struct UdpTab { struct Sym { char a = '?', b = 0; }; struct Row { vector<Sym> in; char st, out; int edge = -1; }; vector<Row> rows; bool seq; };
static bool lvl(char s, char v) { return s == '?' ? true : s == 'b' ? v != 'x' : s == v; }
static bool edgeM(const UdpTab::Sym& s, char o, char n) {
  switch (s.b) { case 'r': return o == '0' && n == '1'; case 'f': return o == '1' && n == '0'; case 'p': return (o == '0' && n != '0') || (o == 'x' && n == '1'); case 'n': return (o == '1' && n != '1') || (o == 'x' && n == '0'); case '*': return o != n; default: return lvl(s.a, o) && lvl(s.b, n) && o != n; }
}
struct UdpEx : Ex {
  UdpTab* t; vector<Ex*> in; string prev; char st;
  char look(const string& c, int e, char old) { const UdpTab::Row* hit = nullptr; for (int pass = 0; pass < 2 && !hit; pass++) for (auto& r : t->rows) { if ((r.edge >= 0) != (pass == 1)) continue; if (r.edge >= 0 && r.edge != e) continue; if (t->seq && !lvl(r.st, st)) continue; bool ok = true; for (size_t i = 0; i < c.size() && ok; i++) ok = (int)i == r.edge ? edgeM(r.in[i], old, c[i]) : lvl(r.in[i].a, c[i]); if (ok) { hit = &r; break; } } return !hit ? 'x' : hit->out == '-' ? st : hit->out; }
  V2 ev(Frame* f) override {
    string c; for (Ex* e : in) { V2 v = e->ev(f); c += v.b ? 'x' : v.a ? '1' : '0'; } if (!t->seq) st = look(c, -1, 0); else { string q = prev; for (size_t i = 0; i < c.size(); i++) if (q[i] != c[i]) { char o = q[i]; q[i] = c[i]; st = look(q, (int)i, o); } prev = c; }
    return st == 'x' ? V2{1, 1} : V2{(u64)(st == '1'), 0}; }
};
void Elab::udpInst(Scope* s, ModuleDecl* u, Item* it, const InstDecl& d) {
  static std::unordered_map<ModuleDecl*, UdpTab*> tabs; UdpTab*& t = tabs[u]; size_t ni = u->ports.size() - 1;
  if (!t) { t = new UdpTab; t->seq = u->udpSeq; for (auto& r : u->rows) { UdpTab::Row q; const string& x = r.in; for (size_t i = 0; i < x.size();) { UdpTab::Sym y; if (x[i] == '(') { y.a = i + 1 < x.size() ? x[i + 1] : '?'; y.b = i + 2 < x.size() ? x[i + 2] : '?'; i += 4; if (q.edge >= 0) err(r.loc, "a primitive table row can have only one edge"); q.edge = (int)q.in.size(); } else { if (strchr("rfpn*", x[i])) { y.b = x[i]; if (q.edge >= 0) err(r.loc, "a primitive table row can have only one edge"); q.edge = (int)q.in.size(); } else y.a = x[i]; i++; } q.in.push_back(y); } if (q.in.size() != ni) { err(r.loc, "primitive table row has %zu inputs, expected %zu", q.in.size(), ni); continue; } if (!u->udpSeq && q.edge >= 0) err(r.loc, "edges are not allowed in a combinational primitive"); q.st = r.state.empty() ? '?' : r.state[0]; q.out = r.out.empty() ? 'x' : r.out[0]; t->rows.push_back(q); } }
  if (!d.conns.empty() && d.conns[0].name) {   // 이름으로 연결. 빠진 입력은 z
    InstDecl* q = new InstDecl(d); q->conns.assign(ni + 1, {}); for (auto& c : d.conns) { bool ok = false; for (size_t i = 0; i <= ni; i++) if (u->ports[i].name == c.name) { q->conns[i] = c; q->conns[i].name = nullptr; ok = true; } if (!ok) { err(d.loc, "primitive '%s' has no port '%s'", u->name->c_str(), c.name ? c.name->c_str() : "?"); return; } }
    for (size_t i = 1; i <= ni; i++) if (!q->conns[i].e) warnAt(d.loc, "input '%s' of primitive '%s' is not connected", u->ports[i].name->c_str(), u->name->c_str()); udpInst(s, u, it, *q); return; }
  if (it->params.size() > 2) { err(d.loc, "primitive '%s' takes at most two delay values", u->name->c_str()); return; }
  if (d.conns.size() != ni + 1) { err(d.loc, "primitive '%s' expects %zu terminals but got %zu", u->name->c_str(), ni + 1, d.conns.size()); return; } int n = instCount(this, d, s); vector<BX*> a; for (auto& c : d.conns) { if (!c.e) { a.push_back(nullptr); continue; } implicitNets(c.e, s); a.push_back(bind(c.e, s)); if (a.back()->op == BO::Stream) { err(c.e->loc, "a streaming concatenation cannot be a gate terminal"); throw CompileError{}; } } vector<Expr*> dl; for (auto& p : it->params) if (p.e) dl.push_back(p.e);
  for (int i = 0; i < std::max(1, n); i++) {
    auto* e = new UdpEx; e->w = 1; e->t = t; e->prev = string(ni, 'x'); e->st = u->udpHasInit ? (u->udpInit == 1 ? '1' : u->udpInit == 0 ? '0' : 'x') : 'x'; auto* c = new CaNode; for (size_t q = 1; q <= ni; q++) { BX* b = a[q] ? term(this, a[q], i, n, d.loc) : mkConst(Value::mkZ(1), tyLogic, d.loc); e->in.push_back(lower(b)); deps(b, c->deps); }
    c->rhs = e; c->w = 1; c->last = Value::mkX(1); if (u->udpHasInit && u->udpSeq) c->last = Value::mkInt(1, u->udpInit == 1), c->init = c->late = c->konst = true; auto* dv = dl.empty() ? nullptr : new vector<Expr*>(dl); c->dly = delaySpec(dv, s); if (!a[0]) continue; BX* o = term(this, a[0], i, n, d.loc); driveNet(o, c, 0, it->str0, it->str1, d.loc); cas.push_back(c); }
}

// ---------------------------------------------------------------- 마무리
void Elab::finishNets() {
  finishSpecify(); std::unordered_set<Driver*> late; for (CaNode* c : cas) for (auto& t : c->t) if (t.mp && t.drv) late.insert(t.drv);   // 경로 지연이 있는 드라이버는 x에서 시작한다
  std::unordered_set<Signal*> done; vector<Signal*> all = caSigs; for (Signal* s : netSigs) all.push_back(s);
  for (Signal* s : all) {
    if (s->alias || !done.insert(s).second) continue; bool isNet = s->flags & SF_NET; T k = s->netKind; bool special = isNet && (k == T::kw_tri0 || k == T::kw_tri1 || k == T::kw_supply0 || k == T::kw_supply1 || k == T::kw_trireg); if (!s->net) { if (!special) continue; s->net = new vector<NetLeaf>; } if (special && s->net->size() < s->ty->leaves) s->net->resize(s->ty->leaves);
    for (u32 lf = 0; lf < s->net->size(); lf++) { NetLeaf& L = (*s->net)[lf]; Value* v = leafValue(s, lf); if (v->k != VK::Int) continue; bool ov = false, hz = false, plain = true, hasIv = false; auto ds = L.drv; std::sort(ds.begin(), ds.end(), [](Driver* a, Driver* b) { return a->lsb < b->lsb; }); i64 end = 0; for (Driver* d : ds) { if (d->lsb < end) { ov = true; if (!isNet || k == T::kw_uwire) { err(d->loc, "'%s' is driven by more than one continuous assignment", s->sym ? s->sym->name->c_str() : "variable"); break; } } end = std::max(end, d->lsb + (i64)d->w); if (!d->s0 || !d->s1) hz = true; if (d->s0 != 6 || d->s1 != 6) plain = false; if (d->isIv) hasIv = true; }
      if (!isNet || (!ov && !hz && !special && !L.res && !hasIv)) continue; Resolver* r = L.res ? L.res : (L.res = new Resolver); r->sig = s; r->leaf = lf; r->w = v->w; r->v = v; r->kind = k; if (!plain || hasIv || k == T::kw_supply0 || k == T::kw_supply1 || k == T::kw_trireg) r->plain = false; r->hold = Value::mkX(v->w); for (Driver* d : L.drv) { d->res = r; d->idx = (int)r->d.size(); r->d.push_back(d); r->val.push_back(d->ca && !d->ca->dly && !late.count(d) ? Value::mkZ(d->w) : Value::mkX(d->w)); } resolvers.push_back(r); } }
  for (CaNode* c : cas) { for (auto& d : c->deps) if (d.sig) addDep(d, c); if (c->isInt && !c->isIv && !c->dly && c->t.size() == 1 && c->w <= 64) { CaTarget& t = c->t[0]; if (t.mp || !t.l.v || t.l.part || t.l.leaf || (t.drv && t.drv->res) || t.w != c->w || !t.l.sig->ty->bits()) continue; c->fast = t.l.sig; } }
  for (CaNode* c : cas) if (c->isIv) if (auto* e = dynamic_cast<SwEx*>(c->rhs)) if (Signal* s = e->src.s; s && s->net && e->src.leaf < s->net->size()) if (Resolver* r = (*s->net)[e->src.leaf].res; r && !r->plain) r->sdep.push_back(c);
  for (CaNode* c : cas) if (c->ic) { std::unordered_set<Resolver*> seen; for (auto& s : c->ic->src) if (s.s->net && s.leaf < s.s->net->size()) if (Resolver* r = (*s.s->net)[s.leaf].res; r && !r->plain && seen.insert(r).second) r->sdep.push_back(c); }   // 강도만 바뀌어도 옮긴다
}
