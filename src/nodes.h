// 식 실행 노드 모음
#pragma once
#include "elab.h"
#include <cmath>

inline V2 X1() { return {1, 1}; }
inline Frame* up(Frame* f, int d) { while (d-- > 0) f = f->up; return f; }
[[noreturn]] void nullDeref(SrcLoc l);

// ---- 기반 ----
struct RealEx : Ex { void evv(Frame* f, Value& o) override { double d = evr(f); if (o.k != VK::Real) { o.clear(); o.k = VK::Real; } o.r = d; } double evr(Frame*) override = 0; };
struct ValEx : Ex { V2 ev(Frame* f) override { Value t; evv(f, t); return t.v2(); } void evw(Frame* f, u64* d) override { Value t; evv(f, t); wv::copy(d, t.words(), t.w); } double evr(Frame* f) override { Value t; evv(f, t); return t.r; } void evv(Frame*, Value&) override = 0; };
struct PlaceEx : Ex {   // 저장된 값을 가리키는 노드. evp만 구현하면 된다
  const Value* evp(Frame* f, Value& t) override = 0;
  V2 ev(Frame* f) override { Value t; return evp(f, t)->v2(); }
  void evw(Frame* f, u64* d) override { Value t; const Value* p = evp(f, t); if (p->w <= 64) { d[0] = p->a; d[1] = p->b; } else wv::copy(d, p->p, p->w); }
  double evr(Frame* f) override { Value t; return evp(f, t)->r; }
  void evv(Frame* f, Value& o) override { Value t; const Value* p = evp(f, t); if (p->k == VK::Int && p->w <= 64) setInt(o, w > p->w && w <= 64 ? w : p->w, p->v2()); else if (p == &t) o = std::move(t); else o = *p; }
};

// ---- 상수와 위치 ----
struct ConstEx : Ex { V2 v; ConstEx(V2 x) : v(x) {} V2 ev(Frame*) override { return v; } };
struct ConstValEx : PlaceEx { Value v; ConstValEx(const Value& x) : v(x) {} const Value* evp(Frame*, Value&) override { return &v; } };
struct RConstEx : RealEx { double v; RConstEx(double d) : v(d) {} double evr(Frame*) override { return v; } };
struct PtrEx : PlaceEx { Value* p; PtrEx(Value* q) : p(q) {} V2 ev(Frame*) override { return {p->a, p->b}; } const Value* evp(Frame*, Value&) override { return p; } };
struct PtrVEx : PlaceEx { Value* p; PtrVEx(Value* q) : p(q) {} const Value* evp(Frame*, Value&) override { return p; } };
struct RPtrEx : PlaceEx { Value* p; RPtrEx(Value* q) : p(q) {} double evr(Frame*) override { return p->r; } const Value* evp(Frame*, Value&) override { return p; } };
struct Loc0Ex : PlaceEx { u32 s; Loc0Ex(u32 n) : s(n) {} V2 ev(Frame* f) override { return {f->s[s].a, f->s[s].b}; } const Value* evp(Frame* f, Value&) override { return &f->s[s]; } };
struct LocNEx : PlaceEx { int d; u32 s; LocNEx(int dd, u32 n) : d(dd), s(n) {} V2 ev(Frame* f) override { f = up(f, d); return {f->s[s].a, f->s[s].b}; } const Value* evp(Frame* f, Value&) override { return &up(f, d)->s[s]; } };
struct LocalVEx : PlaceEx { int d; u32 s; LocalVEx(int dd, u32 n) : d(dd), s(n) {} const Value* evp(Frame* f, Value&) override { return &up(f, d)->s[s]; } };
struct RefEx : PlaceEx { int d; u32 s; RefEx(int dd, u32 n, bool) : d(dd), s(n) {} const Value* evp(Frame* f, Value& t) override { RefObj* r = (RefObj*)up(f, d)->s[s].o; if (r->l.v && !r->l.part) return r->l.v; loadVal(r->l, t); return &t; } };
struct ThisEx : ValEx { void evv(Frame* f, Value& o) override { o = Value::mkObj(f->self); } };
struct PropEx : PlaceEx { Ex* o; u32 n; SrcLoc loc; PropEx(Ex* e, u32 i, SrcLoc l) : o(e), n(i), loc(l) { self = dynamic_cast<ThisEx*>(e) != nullptr; } bool self;
  const Value* evp(Frame* f, Value& t) override { if (self) { if (!f->self) nullDeref(loc); return &f->self->p[n]; } Value q; const Value* p = o->evp(f, q); if (p->k != VK::Obj || !p->o) nullDeref(loc); const Value* r = &((ClassObj*)p->o)->p[n]; if (p == &q && p->o->ref == 1) { t = *r; return &t; } return r; } };
void resolveVif(Obj* o, Atom name, const Type* ty, Loc& l, SrcLoc loc); Scope* vifSub(Obj* o, Atom name, SrcLoc loc);
struct VifEx : PlaceEx { Ex* o; Atom name; SrcLoc loc; bool scope; Obj* last = nullptr; Loc l; VifEx(Ex* e, Atom n, SrcLoc lc, bool s) : o(e), name(n), loc(lc), scope(s) {}
  const Value* evp(Frame* f, Value& t) override { Value q; const Value* p = o->evp(f, q); if (p->k != VK::Obj || !p->o) nullDeref(loc); if (scope) { t = Value::mkObj((Obj*)vifSub(p->o, name, loc)); return &t; } if (p->o != last) { last = p->o; l = Loc(); resolveVif(last, name, nullptr, l, loc); } if (!l.part) return l.v; loadVal(l, t); return &t; } };
struct ElemEx : PlaceEx { Ex* a; IdxEv i; const Type* at; Value dv; bool chk = false;   // chk: 제약의 식이다. 범위 밖을 읽으면 gOob에 센다
  ElemEx(Ex* e, IdxEv x, const Type* t, const Value& d) : a(e), i(x), at(t), dv(d) {}
  const Value* evp(Frame* f, Value& t) override { const Value* p = a->evp(f, t); i64 k; if (!i.get(f, k)) { gOob += chk; return &dv; } if (at->k == Type::Fixed) k = at->pos(k); Agg* g = p->g; if (k < 0 || (u64)k >= g->size()) { gOob += chk; return &dv; } return &g->v[g->head + k]; } };
struct AssocEx : PlaceEx { Ex *a, *k; Value dv; const Type* at; AssocEx(Ex* e, Ex* x, const Value& d, const Type* t) : a(e), k(x), dv(d), at(t) {}
  const Value* evp(Frame* f, Value& t) override { const Value* p = a->evp(f, t); Value q; const Value* kv = k->evp(f, q); if (kv->k == VK::Int && kv->hasX()) return &dv; auto it = p->g->m->find(mkKey(*kv, at->key)); if (it == p->g->m->end()) return p->g->dflt ? p->g->dflt : &dv; return &it->second; } };
struct FieldEx : PlaceEx { Ex* a; u32 n; FieldEx(Ex* e, u32 i) : a(e), n(i) {} const Value* evp(Frame* f, Value& t) override { return &a->evp(f, t)->g->v[n]; } };
struct LhsEx : PlaceEx { const Value* evp(Frame*, Value& t) override { loadVal(*gLhs, t); return &t; } };
struct HoldEx : PlaceEx { Value v; const Value* evp(Frame*, Value&) override { return &v; } };

// ---- 폭 변환 ----
struct MaskEx : Ex { Ex* e; u64 m; MaskEx(Ex* x, u64 k) : e(x), m(k) {} V2 ev(Frame* f) override { V2 v = e->ev(f); return {v.a & m, v.b & m}; } };
struct TruncEx : Ex { Ex* e; u32 from; TruncEx(Ex* x, u32 fr) : e(x), from(fr) { ownW = true; } V2 ev(Frame* f) override { u64* t = WTMP(from); e->evw(f, t); u64 m = maskW(w); return {t[0] & m, t[nW(from)] & m}; } void evw(Frame* f, u64* d) override { if (w <= 64) { V2 v = ev(f); d[0] = v.a; d[1] = v.b; return; } u64* t = WTMP(from); e->evw(f, t); u32 n = nW(w), s = nW(from); for (u32 i = 0; i < n; i++) { d[i] = t[i]; d[n + i] = t[s + i]; } d[n - 1] &= topMask(w); d[2 * n - 1] &= topMask(w); } };
struct SExtEx : Ex { Ex* e; u32 from; u64 m; SExtEx(Ex* x, u32 fr, u32 to) : e(x), from(fr), m(maskW(to)) {} V2 ev(Frame* f) override { V2 v = e->ev(f); return {(u64)sext(v.a, from) & m, (u64)sext(v.b, from) & m}; } };
struct WExtEx : Ex { Ex* e; u32 from; bool sg; WExtEx(Ex* x, u32 fr, bool s) : e(x), from(fr), sg(s) {} void evw(Frame* f, u64* d) override { u64* t = WTMP(from); e->evw(f, t); wv::resize(d, w, t, from, sg); } };
struct To2Ex : Ex { Ex* e; To2Ex(Ex* x) : e(x) {} V2 ev(Frame* f) override { V2 v = e->ev(f); return {v.a & ~v.b, 0}; } };
struct WTo2Ex : Ex { Ex* e; WTo2Ex(Ex* x) : e(x) {} void evw(Frame* f, u64* d) override { e->evw(f, d); u32 n = nW(w); for (u32 i = 0; i < n; i++) { d[i] &= ~d[n + i]; d[n + i] = 0; } } };

// ---- 64비트 이하 연산 ----
struct OAnd { static V2 f(V2 x, V2 y, u64 m) { if (!(x.b | y.b)) return {x.a & y.a, 0}; u64 z = (~x.a & ~x.b) | (~y.a & ~y.b), u = (x.b | y.b) & ~z & m; return {((x.a & y.a) & ~z & m) | u, u}; } };
struct OOr { static V2 f(V2 x, V2 y, u64 m) { if (!(x.b | y.b)) return {x.a | y.a, 0}; u64 o = (x.a & ~x.b) | (y.a & ~y.b), u = (x.b | y.b) & ~o & m; return {o | u, u}; } };
struct OXor { static V2 f(V2 x, V2 y, u64) { u64 u = x.b | y.b; return {(x.a ^ y.a) | u, u}; } };
struct OXnor { static V2 f(V2 x, V2 y, u64 m) { u64 u = x.b | y.b; return {((~(x.a ^ y.a)) & m) | u, u}; } };
struct OAdd { static V2 f(V2 x, V2 y, u64 m) { if (x.b | y.b) return {m, m}; return {(x.a + y.a) & m, 0}; } };
struct OSub { static V2 f(V2 x, V2 y, u64 m) { if (x.b | y.b) return {m, m}; return {(x.a - y.a) & m, 0}; } };
struct OMul { static V2 f(V2 x, V2 y, u64 m) { if (x.b | y.b) return {m, m}; return {(x.a * y.a) & m, 0}; } };
struct OEq { static V2 f(V2 x, V2 y, u64) { u64 u = x.b | y.b; if (!u) return {x.a == y.a, 0}; if ((x.a ^ y.a) & ~u) return {0, 0}; return {1, 1}; } };
struct ONe { static V2 f(V2 x, V2 y, u64) { u64 u = x.b | y.b; if (!u) return {x.a != y.a, 0}; if ((x.a ^ y.a) & ~u) return {1, 0}; return {1, 1}; } };
struct OCeq { static V2 f(V2 x, V2 y, u64) { return {x.a == y.a && x.b == y.b, 0}; } };
struct OCne { static V2 f(V2 x, V2 y, u64) { return {x.a != y.a || x.b != y.b, 0}; } };
struct OWeq { static V2 f(V2 x, V2 y, u64) { u64 c = ~y.b; if ((x.a ^ y.a) & c & ~x.b) return {0, 0}; if (x.b & c) return {1, 1}; return {1, 0}; } };
struct OWne { static V2 f(V2 x, V2 y, u64 m) { V2 r = OWeq::f(x, y, m); return r.b ? r : V2{r.a ^ 1, 0}; } };
struct OLt { static V2 f(V2 x, V2 y, u64) { if (x.b | y.b) return {1, 1}; return {x.a < y.a, 0}; } };
struct OLe { static V2 f(V2 x, V2 y, u64) { if (x.b | y.b) return {1, 1}; return {x.a <= y.a, 0}; } };
struct OGt { static V2 f(V2 x, V2 y, u64) { if (x.b | y.b) return {1, 1}; return {x.a > y.a, 0}; } };
struct OGe { static V2 f(V2 x, V2 y, u64) { if (x.b | y.b) return {1, 1}; return {x.a >= y.a, 0}; } };
template <class O> struct Bin64 : Ex { Ex *x, *y; u64 m; Bin64(Ex* p, Ex* q, u64 k) : x(p), y(q), m(k) {} V2 ev(Frame* f) override { V2 l = x->ev(f); return O::f(l, y->ev(f), m); } };
template <class O> struct BinC64 : Ex { Ex* x; V2 y; u64 m; BinC64(Ex* p, V2 q, u64 k) : x(p), y(q), m(k) {} V2 ev(Frame* f) override { return O::f(x->ev(f), y, m); } };
template <class O> Ex* mkB(Ex* x, Ex* y, u64 m) { if (auto* c = dynamic_cast<ConstEx*>(y)) return new BinC64<O>(x, c->v, m); return new Bin64<O>(x, y, m); }
struct SCmp64 : Ex { T op; Ex *x, *y; u32 cw; SCmp64(T o, Ex* p, Ex* q, u32 n) : op(o), x(p), y(q), cw(n) {} V2 ev(Frame* f) override { V2 l = x->ev(f), r = y->ev(f); if (l.b | r.b) return X1(); i64 a = sext(l.a, cw), b = sext(r.a, cw); return {(u64)(op == T::Lt ? a < b : op == T::Le ? a <= b : op == T::Gt ? a > b : a >= b), 0}; } };
struct Div64 : Ex { Ex *x, *y; u32 n; bool mod, sg; Div64(Ex* p, Ex* q, u32 k, bool md, bool s) : x(p), y(q), n(k), mod(md), sg(s) {}
  V2 ev(Frame* f) override { V2 l = x->ev(f), r = y->ev(f); u64 m = maskW(n); if ((l.b | r.b) || !r.a) return {m, m}; if (sg) { i64 a = sext(l.a, n), b = sext(r.a, n); if (b == -1) return {mod ? 0 : (u64)(-(unsigned __int128)a) & m, 0}; return {(u64)(mod ? a % b : a / b) & m, 0}; } return {(mod ? l.a % r.a : l.a / r.a) & m, 0}; } };
inline Ex* mkBin64(T op, Ex* x, Ex* y, u32 W, bool S) {
  u64 m = maskW(W);
  switch (op) { case T::Plus: return mkB<OAdd>(x, y, m); case T::Minus: return mkB<OSub>(x, y, m); case T::Star: return mkB<OMul>(x, y, m); case T::And: return mkB<OAnd>(x, y, m); case T::Or: return mkB<OOr>(x, y, m); case T::Xor: return mkB<OXor>(x, y, m); case T::Xnor: return mkB<OXnor>(x, y, m); default: return new Div64(x, y, W, op == T::Percent, S); }
}
inline Ex* mkCmp64(T op, Ex* x, Ex* y, u32 cw, bool sg) {
  u64 m = maskW(cw);
  switch (op) { case T::EqEq: return mkB<OEq>(x, y, m); case T::NotEq: return mkB<ONe>(x, y, m); case T::CaseEq: return mkB<OCeq>(x, y, m); case T::CaseNe: return mkB<OCne>(x, y, m); case T::WildEq: return mkB<OWeq>(x, y, m); case T::WildNe: return mkB<OWne>(x, y, m); default: break; }
  if (sg) return new SCmp64(op, x, y, cw);
  switch (op) { case T::Lt: return mkB<OLt>(x, y, m); case T::Le: return mkB<OLe>(x, y, m); case T::Gt: return mkB<OGt>(x, y, m); default: return mkB<OGe>(x, y, m); }
}
struct Shift64 : Ex { T op; Ex *x, *y; u32 n; bool sg; Shift64(T o, Ex* p, Ex* q, u32 k, bool s) : op(o), x(p), y(q), n(k), sg(s) {}
  V2 ev(Frame* f) override { V2 l = x->ev(f), r = y->ev(f); u64 m = maskW(n); if (r.b) return {m, m}; u64 s = r.a; if (op == T::Shl || op == T::AShl) return s >= n ? V2{0, 0} : V2{(l.a << s) & m, (l.b << s) & m}; if (op == T::AShr && sg) { if (s >= n) s = n - 1; return {(u64)(sext(l.a, n) >> s) & m, (u64)(sext(l.b, n) >> s) & m}; } return s >= n ? V2{0, 0} : V2{l.a >> s, l.b >> s}; } };
struct Neg64 : Ex { Ex* x; u64 m; Neg64(Ex* p, u64 k) : x(p), m(k) {} V2 ev(Frame* f) override { V2 v = x->ev(f); if (v.b) return {m, m}; return {(0 - v.a) & m, 0}; } };
struct Not64 : Ex { Ex* x; u64 m; Not64(Ex* p, u64 k) : x(p), m(k) {} V2 ev(Frame* f) override { V2 v = x->ev(f); return {(~v.a & m) | v.b, v.b}; } };
struct Cond64 : Ex { Ex *c, *x, *y; u64 m; Cond64(Ex* q, Ex* p, Ex* r, u64 k) : c(q), x(p), y(r), m(k) {} V2 ev(Frame* f) override { V2 s = c->ev(f); if (!s.b) return s.a ? x->ev(f) : y->ev(f); V2 l = x->ev(f), r = y->ev(f); u64 u = ((l.a ^ r.a) | l.b | r.b) & m; return {l.a | u, u}; } };
struct RedOr64 : Ex { Ex* e; RedOr64(Ex* x) : e(x) {} V2 ev(Frame* f) override { V2 v = e->ev(f); if (v.a & ~v.b) return {1, 0}; return v.b ? X1() : V2{0, 0}; } };
struct Red64 : Ex { T op; Ex* e; u64 m; Red64(T o, Ex* x, u64 k) : op(o), e(x), m(k) {} V2 ev(Frame* f) override {
  V2 v = e->ev(f), r; switch (op) { case T::And: case T::Nand: r = (~v.a & ~v.b & m) ? V2{0, 0} : v.b ? X1() : V2{1, 0}; break; case T::Or: case T::Nor: r = (v.a & ~v.b) ? V2{1, 0} : v.b ? X1() : V2{0, 0}; break; default: r = v.b ? X1() : V2{(u64)__builtin_popcountll(v.a) & 1, 0}; }
  if ((op == T::Nand || op == T::Nor || op == T::Xnor) && !r.b) r.a ^= 1; return r; } };
inline Ex* mkRed64(T op, Ex* x, u64 m) { if (op == T::Or) return new RedOr64(x); return new Red64(op, x, m); }
struct LogEx : Ex { T op; Ex *x, *y; LogEx(T o, Ex* p, Ex* q) : op(o), x(p), y(q) { w = 1; } V2 ev(Frame* f) override {
  V2 l = x->ev(f); switch (op) {
    case T::OrOr: { if (l.a && !l.b) return {1, 0}; V2 r = y->ev(f); if (r.a && !r.b) return {1, 0}; return (l.b | r.b) ? X1() : V2{0, 0}; }
    case T::Arrow: { if (!l.a && !l.b) return {1, 0}; V2 r = y->ev(f); if (r.a && !r.b) return {1, 0}; return (l.b | r.b) ? X1() : V2{0, 0}; }
    case T::Equiv: { V2 r = y->ev(f); return (l.b | r.b) ? X1() : V2{l.a == r.a, 0}; }
    default: { if (!l.a && !l.b) return {0, 0}; V2 r = y->ev(f); if (!r.a && !r.b) return {0, 0}; return (l.b | r.b) ? X1() : V2{1, 0}; } } } };
struct LNotEx : Ex { Ex* x; LNotEx(Ex* p) : x(p) { w = 1; } V2 ev(Frame* f) override { V2 v = x->ev(f); return v.b ? X1() : V2{v.a ^ 1, 0}; } };
struct SelC64 : Ex { Ex* e; u32 s; u64 m; SelC64(Ex* x, u32 k, u64 q) : e(x), s(k), m(q) {} V2 ev(Frame* f) override { V2 v = e->ev(f); return {v.a >> s & m, v.b >> s & m}; } };
struct SelD64 : Ex { Ex* e; u32 aw; IdxEv i; i64 add, mul; u32 sw; bool z; SelD64(Ex* x, u32 a, IdxEv q, i64 ad, i64 mu, u32 s, bool t) : e(x), aw(a), i(q), add(ad), mul(mu), sw(s), z(t) {}
  V2 ev(Frame* f) override { i64 k; u64 m = maskW(sw); V2 v = e->ev(f); if (!i.get(f, k)) return z ? V2{0, 0} : V2{m, m}; k = k * mul + add; if (k >= 0 && k + sw <= aw) return {v.a >> k & m, v.b >> k & m}; V2 r{0, 0}; for (u32 j = 0; j < sw; j++) { i64 q = k + j; if (q < 0 || q >= (i64)aw) { if (!z) { r.a |= 1ull << j; r.b |= 1ull << j; } } else { r.a |= (v.a >> q & 1) << j; r.b |= (v.b >> q & 1) << j; } } return r; } };
struct SelEx : Ex { Ex* e; u32 aw; IdxEv i; i64 add, mul; u32 sw; bool z; SelEx(Ex* x, u32 a, IdxEv q, i64 ad, i64 mu, u32 s, bool t) : e(x), aw(a), i(q), add(ad), mul(mu), sw(s), z(t) {}
  V2 ev(Frame* f) override { u64 t[2]; if (sw > 64) { u64* q = WTMP(sw); evw(f, q); return {q[0], q[nW(sw)]}; } evw(f, t); return {t[0], t[1]}; }
  void evw(Frame* f, u64* d) override { i64 k = 0; if (i.e && !i.get(f, k)) { if (z) wv::zero(d, sw); else wv::allX(d, sw); return; } k = i.e ? k * mul + add : add; Value t; const Value* p = e->evp(f, t); const u64* s = p->words(); u32 n = nW(aw);
    if (sw <= 64 && k >= 0 && k + sw <= aw) { u32 q = (u32)k / 64, r = (u32)k % 64; u64 m = maskW(sw), a = s[q] >> r, b = s[n + q] >> r; if (r && r + sw > 64) { a |= s[q + 1] << (64 - r); b |= s[n + q + 1] << (64 - r); } d[0] = a & m; d[1] = b & m; return; }
    if (z) wv::extract0(d, sw, s, aw, k); else wv::extract(d, sw, s, aw, k); } };
struct Concat2 : Ex { Ex *x, *y; u32 s; Concat2(Ex* p, Ex* q, u32 k) : x(p), y(q), s(k) {} V2 ev(Frame* f) override { V2 l = x->ev(f), r = y->ev(f); return {l.a << s | r.a, l.b << s | r.b}; } };
struct DropEx : Ex { Ex* x; DropEx(Ex* p) : x(p) { two = true; } V2 ev(Frame* f) override { u64* t = WTMP(x->w); x->evw(f, t); return {0, 0}; } };   // {0{f()}}: 실행만 하고 값은 버린다
struct Concat64 : Ex { struct P { Ex* e; u32 sh; }; vector<P> k; V2 ev(Frame* f) override { V2 r{0, 0}; for (auto& p : k) { V2 v = p.e->ev(f); r.a |= v.a << p.sh; r.b |= v.b << p.sh; } return r; } };
struct Repl64 : Ex { Ex* e; u32 kw, n; Repl64(Ex* x, u32 k, u32 c) : e(x), kw(k), n(c) {} V2 ev(Frame* f) override { V2 v = e->ev(f), r{0, 0}; for (u32 i = 0; i < n; i++) { r.a |= v.a << (i * kw); r.b |= v.b << (i * kw); } return r; } };
struct OrListEx : Ex { vector<Ex*> k; V2 ev(Frame* f) override { bool x = false; for (Ex* e : k) { V2 v = e->ev(f); if (v.b) x = true; else if (v.a) return {1, 0}; } return x ? X1() : V2{0, 0}; } };

// ---- 64비트 초과 ----
struct WBinEx : Ex { T op; Ex *x, *y; bool sg; WBinEx(T o, Ex* p, Ex* q, bool s) : op(o), x(p), y(q), sg(s) {}
  void evw(Frame* f, u64* d) override {
    u64 *l = WTMP(w), *r = WTMP(w); x->evw(f, l); y->evw(f, r); u32 n = nW(w);
    switch (op) { case T::Plus: wv::add(d, l, r, w); return; case T::Minus: wv::sub(d, l, r, w); return; case T::Star: wv::mul(d, l, r, w); return; case T::Slash: wv::divmod(d, nullptr, l, r, w, sg); return; case T::Percent: wv::divmod(nullptr, d, l, r, w, sg); return; default: break; }
    for (u32 i = 0; i < n; i++) { u64 m = i == n - 1 ? topMask(w) : ~0ull; V2 a{l[i], l[n + i]}, b{r[i], r[n + i]}, q = op == T::And ? OAnd::f(a, b, m) : op == T::Or ? OOr::f(a, b, m) : op == T::Xor ? OXor::f(a, b, m) : OXnor::f(a, b, m); d[i] = q.a; d[n + i] = q.b; } } };
struct WShiftEx : Ex { T op; Ex *x, *y; u32 yw; bool sg; WShiftEx(T o, Ex* p, Ex* q, u32 k, bool s) : op(o), x(p), y(q), yw(k), sg(s) {}
  V2 ev(Frame* f) override { u64 t[2]; evw(f, t); return {t[0], t[1]}; }
  void evw(Frame* f, u64* d) override { u64 *l = WTMP(w), *r = WTMP(yw); x->evw(f, l); y->evw(f, r); if (wv::hasX(r, yw)) { wv::allX(d, w); return; } u64 s = r[0]; for (u32 i = 1; i < nW(yw); i++) if (r[i]) s = ~0ull; if (op == T::Shl || op == T::AShl) wv::shl(d, l, w, s); else wv::shr(d, l, w, s, op == T::AShr && sg); } };
struct PowEx : Ex { Ex *x, *y; bool xs; u32 yw; bool ys; PowEx(Ex* p, Ex* q, bool a, u32 k, bool b) : x(p), y(q), xs(a), yw(k), ys(b) { ownW = true; } V2 ev(Frame* f) override { u64 t[2]; evw(f, t); return {t[0], t[1]}; } void evw(Frame* f, u64* d) override { u64 *l = WTMP(w), *r = WTMP(yw); x->evw(f, l); y->evw(f, r); wv::pow(d, l, w, xs, r, yw, ys); } };
struct WUnEx : Ex { T op; Ex* x; WUnEx(T o, Ex* p) : op(o), x(p) {} void evw(Frame* f, u64* d) override { u64* l = WTMP(w); x->evw(f, l); if (op == T::Minus) { wv::neg(d, l, w); return; } u32 n = nW(w); for (u32 i = 0; i < n; i++) { u64 m = i == n - 1 ? topMask(w) : ~0ull; d[i] = (~l[i] & m) | l[n + i]; d[n + i] = l[n + i]; } } };
struct WCondEx : Ex { Ex *c, *x, *y; WCondEx(Ex* q, Ex* p, Ex* r) : c(q), x(p), y(r) {} void evw(Frame* f, u64* d) override { V2 s = c->ev(f); if (!s.b) { (s.a ? x : y)->evw(f, d); return; } u64 *l = WTMP(w), *r = WTMP(w); x->evw(f, l); y->evw(f, r); u32 n = nW(w); for (u32 i = 0; i < n; i++) { u64 u = (l[i] ^ r[i]) | l[n + i] | r[n + i]; d[i] = l[i] | u; d[n + i] = u; } } };
inline V2 cmpWords(T op, const u64* x, const u64* y, u32 w, bool sg) {
  u32 n = nW(w);
  switch (op) {
    case T::CaseEq: return {wv::same(x, y, w), 0}; case T::CaseNe: return {!wv::same(x, y, w), 0};
    case T::EqEq: case T::NotEq: { bool u = false; for (u32 i = 0; i < n; i++) { u64 b = x[n + i] | y[n + i]; if ((x[i] ^ y[i]) & ~b) return {op == T::NotEq, 0}; if (b) u = true; } return u ? X1() : V2{op == T::EqEq, 0}; }
    case T::WildEq: case T::WildNe: { bool u = false; for (u32 i = 0; i < n; i++) { u64 c = ~y[n + i]; if ((x[i] ^ y[i]) & c & ~x[n + i]) return {op == T::WildNe, 0}; if (x[n + i] & c) u = true; } return u ? X1() : V2{op == T::WildEq, 0}; }
    default: { if (wv::hasX(x, w) || wv::hasX(y, w)) return X1(); int c = wv::cmp(x, y, w, sg); return {(u64)(op == T::Lt ? c < 0 : op == T::Le ? c <= 0 : op == T::Gt ? c > 0 : c >= 0), 0}; } }
}
struct WCmpEx : Ex { T op; Ex *x, *y; u32 cw; bool sg; WCmpEx(T o, Ex* p, Ex* q, u32 n, bool s) : op(o), x(p), y(q), cw(n), sg(s) {} V2 ev(Frame* f) override { u64 *l = WTMP(cw), *r = WTMP(cw); x->evw(f, l); y->evw(f, r); return cmpWords(op, l, r, cw, sg); } };
struct RedWEx : Ex { T op; Ex* e; u32 n; RedWEx(T o, Ex* x, u32 k) : op(o), e(x), n(k) {} V2 ev(Frame* f) override { Value t; const Value* p = e->evp(f, t); const u64* s = p->words(); int r = op == T::And || op == T::Nand ? wv::redAnd(s, n) : op == T::Or || op == T::Nor ? wv::redOr(s, n) : wv::redXor(s, n); if (r == 2) return X1(); if (op == T::Nand || op == T::Nor || op == T::Xnor) r ^= 1; return {(u64)r, 0}; } };
struct WConcatEx : Ex { struct P { Ex* e; u32 off, w; }; vector<P> k; u32 rep = 1;
  void evw(Frame* f, u64* d) override { wv::zero(d, w); u32 n = nW(w); for (auto& p : k) { if (p.w <= 64) { V2 v = p.e->ev(f); for (u32 r = 0; r < rep; r++) { u32 o = p.off + r * p.w, q = o / 64, s = o % 64; d[q] |= v.a << s; d[n + q] |= v.b << s; if (s && s + p.w > 64) { d[q + 1] |= v.a >> (64 - s); d[n + q + 1] |= v.b >> (64 - s); } } } else { u64* t = WTMP(p.w); p.e->evw(f, t); for (u32 r = 0; r < rep; r++) wv::insert(d, w, t, p.w, p.off + r * p.w); } } } };

// ---- 실수 ----
struct RPlace {};
struct RCmpEx : Ex { T op; Ex *x, *y; RCmpEx(T o, Ex* p, Ex* q) : op(o), x(p), y(q) { w = 1; two = true; } V2 ev(Frame* f) override { double a = x->evr(f), b = y->evr(f); bool r; switch (op) { case T::EqEq: case T::CaseEq: r = a == b; break; case T::NotEq: case T::CaseNe: r = a != b; break; case T::Lt: r = a < b; break; case T::Le: r = a <= b; break; case T::Gt: r = a > b; break; default: r = a >= b; } return {r, 0}; } };
struct RBinEx : RealEx { T op; Ex *x, *y; RBinEx(T o, Ex* p, Ex* q) : op(o), x(p), y(q) {} double evr(Frame* f) override { double a = x->evr(f), b = y->evr(f); switch (op) { case T::Plus: return a + b; case T::Minus: return a - b; case T::Star: return a * b; case T::Slash: return a / b; default: return std::pow(a, b); } } };
struct RNegEx : RealEx { Ex* x; RNegEx(Ex* p) : x(p) {} double evr(Frame* f) override { return -x->evr(f); } };
struct RCondEx : RealEx { Ex *c, *x, *y; RCondEx(Ex* q, Ex* p, Ex* r) : c(q), x(p), y(r) {} double evr(Frame* f) override { V2 s = c->ev(f); if (s.b) { double a = x->evr(f), b = y->evr(f); return a == b ? a : 0.0; } return s.a ? x->evr(f) : y->evr(f); } };
struct IToREx : RealEx { Ex* e; u32 n; bool sg; IToREx(Ex* x, u32 k, bool s) : e(x), n(k), sg(s) {} double evr(Frame* f) override { if (n <= 64) { V2 v = e->ev(f); u64 a = v.a & ~v.b; return sg ? (double)sext(a, n) : (double)a; } u64* t = WTMP(n); e->evw(f, t); return wv::toReal(t, n, sg); } };
struct RToIEx : Ex { Ex* e; RToIEx(Ex* x) : e(x) { ownW = true; } V2 ev(Frame* f) override { u64 t[2]; wv::fromReal(t, w, e->evr(f)); return {t[0], t[1]}; } void evw(Frame* f, u64* d) override { wv::fromReal(d, w, e->evr(f)); } };
struct ToFloatEx : RealEx { Ex* e; ToFloatEx(Ex* x) : e(x) {} double evr(Frame* f) override { return (double)(float)e->evr(f); } };
struct StrToRealEx : RealEx { Ex* e; StrToRealEx(Ex* x) : e(x) {} double evr(Frame* f) override { Value t; return strtod(e->evp(f, t)->str().c_str(), nullptr); } };

// ---- 문자열, 핸들, 집합체 ----
struct ObjEqEx : Ex { Ex *x, *y; bool ne; ObjEqEx(Ex* p, Ex* q, bool n) : x(p), y(q), ne(n) { w = 1; two = true; } V2 ev(Frame* f) override { Value s, t; const Value *a = x->evp(f, s), *b = y->evp(f, t); return {(a->o == b->o) != ne, 0}; } };
struct StrCmpEx : Ex { T op; Ex *x, *y; StrCmpEx(T o, Ex* p, Ex* q) : op(o), x(p), y(q) { w = 1; two = true; } V2 ev(Frame* f) override { Value s, t; int c = x->evp(f, s)->str().compare(y->evp(f, t)->str()); bool r; switch (op) { case T::EqEq: case T::CaseEq: r = !c; break; case T::NotEq: case T::CaseNe: r = c; break; case T::Lt: r = c < 0; break; case T::Le: r = c <= 0; break; case T::Gt: r = c > 0; break; default: r = c >= 0; } return {r, 0}; } };
int valEq(const Value& a, const Value& b, bool exact);   // 1 같음, 0 다름, 2 모름
struct AggEqEx : Ex { T op; Ex *x, *y; AggEqEx(T o, Ex* p, Ex* q) : op(o), x(p), y(q) { w = 1; } V2 ev(Frame* f) override { Value s, t; const Value* a = x->evp(f, s); int r = valEq(*a, *y->evp(f, t), op == T::CaseEq || op == T::CaseNe); if (r == 2) return X1(); if (op == T::NotEq || op == T::CaseNe) r ^= 1; return {(u64)r, 0}; } };
struct InArrEx : Ex { Ex *x, *y; InArrEx(Ex* p, Ex* q) : x(p), y(q) { w = 1; } V2 ev(Frame* f) override; };
struct VCondEx : ValEx { Ex *c, *x, *y; const Type* t; VCondEx(Ex* q, Ex* p, Ex* r, const Type* ty) : c(q), x(p), y(r), t(ty) {} void evv(Frame* f, Value& o) override { V2 s = c->ev(f); if (s.b) { Value a, b; x->evv(f, a); y->evv(f, b); if (valEq(a, b, true) == 1) o = std::move(a); else o = defVal(t); return; } (s.a ? x : y)->evv(f, o); } const Value* evp(Frame* f, Value& tmp) override { V2 s = c->ev(f); if (s.b) { evv(f, tmp); return &tmp; } return (s.a ? x : y)->evp(f, tmp); } };
struct StrIdxEx : Ex { Ex* e; IdxEv i; StrIdxEx(Ex* x, IdxEv q) : e(x), i(q) {} V2 ev(Frame* f) override { i64 k; Value t; const string& s = e->evp(f, t)->str(); if (!i.get(f, k) || k < 0 || k >= (i64)s.size()) return {0, 0}; return {(u64)(u8)s[k], 0}; } };
struct StrToIEx : Ex { Ex* e; StrToIEx(Ex* x) : e(x) { ownW = true; } V2 ev(Frame* f) override { u64 t[2]; evw(f, t); return {t[0], t[1]}; } void evw(Frame* f, u64* d) override { Value t; const string& s = e->evp(f, t)->str(); wv::zero(d, w); for (size_t i = 0; i < s.size(); i++) { size_t b = (s.size() - 1 - i) * 8; if (b < w) d[b / 64] |= (u64)(u8)s[i] << (b % 64); } d[nW(w) - 1] &= topMask(w); } };
struct IToStrEx : ValEx { Ex* e; IToStrEx(Ex* x) : e(x) {} void evv(Frame* f, Value& o) override { Value t; const Value* p = e->evp(f, t); string s; for (i64 i = ((i64)p->w + 7) / 8 - 1; i >= 0; i--) { int c = 0; for (int j = 7; j >= 0; j--) { u32 b = (u32)i * 8 + j; V2 q = b < p->w ? wv::bit(p->words(), p->w, b) : V2{0, 0}; c = c << 1 | (q.a & ~q.b & 1); } if (c) s += (char)c; } o = Value::mkStr(std::move(s)); } };
struct StrCatEx : ValEx { vector<Ex*> k; void evv(Frame* f, Value& o) override { string s; for (Ex* e : k) { Value t; s += e->evp(f, t)->str(); } o = Value::mkStr(std::move(s)); } };
struct StrReplEx : ValEx { Ex* e; IdxEv n; StrReplEx(Ex* x, IdxEv i) : e(x), n(i) {} void evv(Frame* f, Value& o) override { i64 c; Value t; const string& s = e->evp(f, t)->str(); string r; if (n.get(f, c)) for (i64 i = 0; i < c; i++) r += s; o = Value::mkStr(std::move(r)); } };
struct BitsToInt : Ex { Ex* e; const Type* t; bool exact; BitsToInt(Ex* x, const Type* ty, bool q = false) : e(x), t(ty), exact(q) { ownW = true; } V2 ev(Frame* f) override { u64* d = WTMP(w); evw(f, d); return {d[0], d[nW(w)]}; } void evw(Frame* f, u64* d) override { Value v; const Value* p = e->evp(f, v); Bits b; packBits(*p, t, b); if (exact && b.size() < w) b.insert(b.begin(), w - b.size(), 0); bitsToWords(b, w, d); } };
struct BitsToAgg : ValEx { Ex* e; const Type *f0, *t; BitsToAgg(Ex* x, const Type* a, const Type* b) : e(x), f0(a), t(b) {} void evv(Frame* f, Value& o) override { Value v; const Value* p = e->evp(f, v); Bits b; packBits(*p, f0, b); size_t pos = 0; unpackBits(b, pos, t, o, true); } };
struct ArrConvEx : ValEx { Ex* e; const Type *f0, *t; SrcLoc loc; ArrConvEx(Ex* x, const Type* a, const Type* b, SrcLoc l) : e(x), f0(a), t(b), loc(l) {} void evv(Frame* f, Value& o) override; };
struct AggEx : ValEx { Type* t; vector<Ex*> k; vector<bool> arr; bool splice = false; Ex* dflt = nullptr; SrcLoc loc; void evv(Frame* f, Value& o) override; };
struct SliceEx : ValEx { Ex* e; IdxEv i; i64 add, mul; u32 n; const Type* t; SliceEx(Ex* x, IdxEv q, i64 a, i64 m, u32 c, const Type* ty) : e(x), i(q), add(a), mul(m), n(c), t(ty) {} void evv(Frame* f, Value& o) override; };
struct QSliceEx : ValEx { Ex* e; IdxEv lo, hi; const Type *at, *t; QSliceEx(Ex* x, IdxEv a, IdxEv b, const Type* p, const Type* q) : e(x), lo(a), hi(b), at(p), t(q) {} void evv(Frame* f, Value& o) override; };
void streamOrder(Bits& b, u32 n);
struct StreamEx : ValEx { bool rev = false, fixed = true; u32 n = 1; const Type* t; vector<Ex*> k; vector<const Type*> ty; void evv(Frame* f, Value& o) override; };
struct NewArrEx : ValEx { IdxEv n; Ex* init; const Type* t; NewArrEx(IdxEv i, Ex* e, const Type* ty) : n(i), init(e), t(ty) {} void evv(Frame* f, Value& o) override; };
struct NewCopyEx : ValEx { Ex* e; NewCopyEx(Ex* x) : e(x) {} void evv(Frame* f, Value& o) override; };

// ---- 호출과 대입 식 ----
struct OutT { Lx* l; u32 off, w; HoldEx* hold; Ex* ev = nullptr; bool two = false; };   // ev: 문자열의 글자처럼 자리가 없는 대상에 쓰는 식(값은 hold에서 읽는다)
Ex* mkBox(Ex* e, const Type* t);
struct CallArg { ast::Dir dir; Type* ty; u32 slot; Signal* sig; Ex* in = nullptr; Lx* out = nullptr; vector<OutT>* targets = nullptr; Ex* outConv = nullptr; const Type* aty = nullptr; };   // aty: 준 인자의 타입
struct CallEx : ValEx {
  bool nest = false, nn = false;   // nest: 인자 식 안에 함수 호출이 있다. nn: 내장 클래스라서 null이면 바로 오류
  FuncInfo* fn; Ex* self = nullptr; bool virt = false; Atom vifName = nullptr; vector<CallArg> args; Type* ret = nullptr; SrcLoc loc;
  Frame* enter(Frame* f, FuncInfo*& tgt, ClassObj* obj = nullptr); void leave(Frame* f, Frame* c, FuncInfo* tgt);
  V2 ev(Frame* f) override; void evv(Frame* f, Value& o) override; void evw(Frame* f, u64* d) override { Value t; evv(f, t); wv::copy(d, t.words(), t.w); }
};
struct NewEx : ValEx { ClassType* cls; CallEx* ctor = nullptr; void evv(Frame* f, Value& o) override; };
struct IncDecEx : ValEx { Lx* l; Ex* n; bool post; IncDecEx(Lx* a, Ex* b, bool p) : l(a), n(b), post(p) {} void evv(Frame* f, Value& o) override { Loc L; l->loc(f, L); Loc* sv = gLhs; gLhs = &L; Value old, nv; if (post) loadVal(L, old); n->evv(f, nv); gLhs = sv; if (post) { storeVal(L, std::move(nv)); o = std::move(old); } else { o = nv; storeVal(L, std::move(nv)); } } };

u32 rtRandom();   // 현재 스레드의 난수
struct RandCaseEx : Ex { vector<Ex*> k; V2 ev(Frame* f) override { u64 sum = 0; vector<u64> v; for (Ex* e : k) { v.push_back(e->ev(f).a); sum += v.back(); } if (!sum) return {k.size(), 0}; u64 r = ((u64)rtRandom() << 32 | rtRandom()) % sum; for (size_t i = 0; i < v.size(); i++) { if (r < v[i]) return {i, 0}; r -= v[i]; } return {k.size(), 0}; } };

// ---- 좌변 ----
struct SigLx : Lx { Loc l; void loc(Frame*, Loc& o) override { o = l; } };
struct LocalLx : Lx { int d; u32 s, w; LocalLx(int a, u32 b, u32 c) : d(a), s(b), w(c) {} void loc(Frame* f, Loc& o) override { f = up(f, d); o.v = &f->s[s]; o.w = w; o.wl = &f->waiters; } };
struct RefLx : Lx { int d; u32 s, w; RefLx(int a, u32 b, u32 c) : d(a), s(b), w(c) {} void loc(Frame* f, Loc& o) override { o = ((RefObj*)up(f, d)->s[s].o)->l; } };
struct PropLx : Lx { Ex* e; u32 n, w; SrcLoc at; PropLx(Ex* x, u32 i, u32 c, SrcLoc l) : e(x), n(i), w(c), at(l) {} void loc(Frame* f, Loc& o) override { Value q; const Value* p = e->evp(f, q); if (p->k != VK::Obj || !p->o) nullDeref(at); ClassObj* c = (ClassObj*)p->o; o.v = &c->p[n]; o.w = w; o.wl = &c->waiters; o.hold = c; } };
struct VifLx : Lx { Ex* e; Atom name; const Type* ty; SrcLoc at; Obj* last = nullptr; Loc l; VifLx(Ex* x, Atom n, const Type* t, SrcLoc a) : e(x), name(n), ty(t), at(a) {} void loc(Frame* f, Loc& o) override { Value q; const Value* p = e->evp(f, q); if (p->k != VK::Obj || !p->o) nullDeref(at); if (p->o != last) { last = p->o; l = Loc(); resolveVif(last, name, ty, l, at); } o = l; } };
struct ElemLx : Lx { Lx* b; IdxEv i; const Type* at; u32 w; SrcLoc loc_; ElemLx(Lx* x, IdxEv q, const Type* t, u32 c, SrcLoc l) : b(x), i(q), at(t), w(c), loc_(l) {} void loc(Frame* f, Loc& o) override; };
struct AssocLx : Lx { Lx* b; Ex* k; const Type* at; u32 w; SrcLoc loc_; Value dv; AssocLx(Lx* x, Ex* q, const Type* t, u32 c, SrcLoc l) : b(x), k(q), at(t), w(c), loc_(l), dv(defVal(t->el)) {} void loc(Frame* f, Loc& o) override; };
struct FieldLx : Lx { Lx* b; u32 n; const Type* t; FieldLx(Lx* x, u32 i, const Type* ty) : b(x), n(i), t(ty) {} void loc(Frame* f, Loc& o) override { b->loc(f, o); if (!o.v) return; o.v = &o.v->g->v[n]; o.leaf += t->f[n].off; o.w = t->f[n].ty->w; } };
struct SelLx : Lx { Lx* b; i64 add, mul; u32 sw, bw; IdxEv i; SelLx(Lx* x, i64 a, i64 m, u32 s, u32 c) : b(x), add(a), mul(m), sw(s), bw(c) {}
  void loc(Frame* f, Loc& o) override { b->loc(f, o); i64 k = 0; if (i.e && !i.get(f, k)) { o.v = nullptr; return; } k = i.e ? k * mul + add : add; if (k >= (i64)bw || k + (i64)sw <= 0) { o.v = nullptr; return; } if (o.part && (k < 0 || k + sw > bw)) { if (!o.cw) { o.clo = o.lsb; o.cw = o.w; } } o.lsb += k; o.w = sw; o.part = true; } };
